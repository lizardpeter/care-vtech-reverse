#!/usr/bin/env python3
"""Reproducible full C++26 build/CTest gate with honest coverage accounting."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import time


def execute(name: str, command: list[str], root: Path, reports: Path,
            stages: list[dict], env: dict[str, str]) -> None:
    log = reports / (name + '.log')
    started = time.monotonic()
    outcome = {'name': name, 'argv': command, 'log': str(log), 'exit_code': None}
    stages.append(outcome)
    try:
        with log.open('w', encoding='utf-8', errors='replace') as output:
            result = subprocess.run(command, cwd=root, env=env, stdout=output,
                                    stderr=subprocess.STDOUT, check=False)
            outcome['exit_code'] = result.returncode
    except OSError as exc:
        outcome['error'] = str(exc)
        log.write_text(str(exc) + '\n', encoding='utf-8')
    finally:
        outcome['seconds'] = round(time.monotonic() - started, 3)
    if outcome['exit_code'] != 0:
        print(f'FAILED {name}: {log}', file=sys.stderr)
        raise RuntimeError(f'{name} failed')
    print(f'PASS {name} ({outcome["seconds"]}s)')



def attest_compiled_generated(manifest: Path, source: Path, report_path: Path) -> dict:
    """Only call after the *entire* CMake build succeeded.

    The generated C++ translation unit is linked into care_runtime by
    reconstruction-cpp/CMakeLists.txt; an unfinished configure or stale
    generator manifest is not sufficient evidence.
    """
    if not manifest.is_file() or not source.is_file():
        raise ValueError('Missing compiled Ghidra generator output')
    data = json.loads(manifest.read_text(encoding='utf-8'))
    entries = data.get('functions')
    if not isinstance(entries, list) or data.get('function_count') != len(entries):
        raise ValueError('Generated address manifest is incomplete or inconsistent')
    body = source.read_text(encoding='utf-8')
    found = set()
    for item in entries:
        addr = item.get('address') if isinstance(item, dict) else None
        if not isinstance(addr, str) or re.fullmatch(r'0x[0-9A-Fa-f]{6}', addr) is None:
            raise ValueError('Malformed generated original address')
        normalized = addr[2:].upper()
        if normalized in found:
            raise ValueError('Duplicate generated original address: ' + addr)
        found.add(normalized)
        if re.search(r'\bfn_' + normalized + r'\s*\(', body) is None:
            raise ValueError('Generated function missing from compiled translation unit: ' + addr)
    proof = {
        'schema': 'care-ghidra-generated-compiled-v1',
        'successful_compilation': True,
        'function_count': len(entries),
        'generated_source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
        'generator_manifest_sha256': hashlib.sha256(manifest.read_bytes()).hexdigest(),
        'functions': [{'address': '0x' + addr} for addr in sorted(found)],
    }
    report_path.write_text(json.dumps(proof, indent=2) + '\n', encoding='utf-8')
    return proof


def configure_command(cpp: Path, build: Path, configuration: str,
                      retail_rom: Path | None = None) -> list[str]:
    # Override cached diagnostic/ROM values: a previous diagnostics-only
    # configure must never satisfy the full native build gate.
    return ['cmake', '-S', str(cpp), '-B', str(build),
            '-DBUILD_TESTING=ON', '-DCARE_DIAGNOSTICS_ONLY=OFF',
            '-DCARE_RETAIL_ROM:FILEPATH=' + (str(retail_rom) if retail_rom else ''),
            '-DCMAKE_BUILD_TYPE=' + configuration]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo-root', type=Path,
                        default=Path(__file__).resolve().parents[1])
    parser.add_argument('--build-dir', type=Path, default=Path('build/native-cpp26'))
    parser.add_argument('--reports', type=Path, default=Path('build/native-pipeline-report'))
    parser.add_argument('--configuration', choices=('Release', 'Debug'), default='Release')
    parser.add_argument('--parallel', type=int, default=min(8, os.cpu_count() or 2))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--retail-rom', type=Path,
                        help='Optional assembled cartridge for actual ROM-backed CTest regressions')
    args = parser.parse_args()
    root = args.repo_root.resolve()
    build = (root / args.build_dir).resolve()
    reports = (root / args.reports).resolve()
    reports.mkdir(parents=True, exist_ok=True)
    if args.parallel < 1:
        parser.error('--parallel must be >= 1')
    retail_rom = (root / args.retail_rom).resolve() if args.retail_rom else None
    if retail_rom is not None and not retail_rom.is_file():
        parser.error(f'Missing assembled retail ROM: {retail_rom}')
    # A failed rerun must not leave a previous successful attestation behind.
    for previous in ('generated-compiled.json', 'build-gate.json'):
        (reports / previous).unlink(missing_ok=True)
    corpus = root / 'analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz'
    cpp = root / 'reconstruction-cpp'
    for file in (corpus, cpp / 'CMakeLists.txt',
                 root / 'tools/audit_ghidra_native_coverage.py',
                 root / 'tools/plan_native_batches.py'):
        if not file.is_file():
            parser.error(f'Missing required repository input: {file}')
    env = os.environ.copy()
    stages: list[dict] = []
    report = {'schema': 'care-native-build-gate-v1', 'configuration': args.configuration,
              'sanitizers': args.sanitizers, 'complete_build_passed': False,
              'retail_rom_tests_requested': retail_rom is not None,
              'all_ctest_passed': False, 'retail_equivalence_verified': False,
              'stages': stages}
    try:
        # Build first. Previously the planner marked already-generated,
        # compilable original functions as unresolved and repeated the work.
        command = configure_command(cpp, build, args.configuration, retail_rom)
        if shutil.which('ninja'):
            command.extend(['-G', 'Ninja'])
        if args.sanitizers:
            flags = '-fsanitize=address,undefined -fno-omit-frame-pointer'
            command.extend(['-DCMAKE_CXX_FLAGS=' + flags,
                            '-DCMAKE_EXE_LINKER_FLAGS=' + flags])
        execute('configure', command, root, reports, stages, env)
        execute('build', ['cmake', '--build', str(build), '--config', args.configuration,
                          '--parallel', str(args.parallel)], root, reports, stages, env)
        report['complete_build_passed'] = True
        generated_dir = build / 'care-ghidra-generated'
        proof_path = reports / 'generated-compiled.json'
        proof = attest_compiled_generated(generated_dir / 'manifest.json',
                                          generated_dir / 'RetailBulkReconstruction.cpp',
                                          proof_path)
        report['generated_source_functions_compiled'] = proof['function_count']
        execute('audit', [sys.executable, str(root / 'tools/audit_ghidra_native_coverage.py'),
                          str(corpus), str(cpp), '--out', str(reports / 'coverage'),
                          '--generated-manifest', str(proof_path)],
                root, reports, stages, env)
        summary = json.loads((reports / 'coverage/summary.json').read_text(encoding='utf-8'))
        report['native_source_including_verified_generated'] = summary['states'].get('native_source', 0)
        execute('batch-plan', [sys.executable, str(root / 'tools/plan_native_batches.py'),
                               str(corpus), str(reports / 'coverage/functions.csv'),
                               '--out', str(reports / 'batches'), '--batch-size', '48'],
                root, reports, stages, env)
        execute('ctest', ['ctest', '--test-dir', str(build), '--output-on-failure',
                          '-C', args.configuration, '--parallel', str(args.parallel),
                          '--no-tests=error'], root, reports, stages, env)
        report['all_ctest_passed'] = True
        report['success'] = True
    except (RuntimeError, ValueError, json.JSONDecodeError) as exc:
        report['success'] = False
        report['failure'] = str(exc)
    finally:
        (reports / 'build-gate.json').write_text(
            json.dumps(report, indent=2) + '\n', encoding='utf-8')
        print('Report:', reports / 'build-gate.json')
    return 0 if report['success'] else 1


if __name__ == '__main__':
    raise SystemExit(main())

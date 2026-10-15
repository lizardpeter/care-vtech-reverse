#!/usr/bin/env python3
"""Generate deterministic Ghidra source-backed work packets, not linkage claims."""
from __future__ import annotations
import argparse
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re
import tarfile

CALL = re.compile(r'\bFUN_([0-9a-fA-F]{6})\s*\(')
NAME = re.compile(r'functions/([0-9a-fA-F]{6})\.c')


def prepare(corpus_file: Path, audit_file: Path, out: Path,
            batch_size: int, limit: int, expected: int = 1264) -> dict:
    with tarfile.open(corpus_file, 'r:gz') as archive:
        source = {}
        for member in archive.getmembers():
            match = NAME.fullmatch(member.name)
            if match and member.isfile():
                file = archive.extractfile(member)
                if file is None:
                    raise ValueError(f'Missing corpus member: {member.name}')
                key = match.group(1).upper()
                if key in source:
                    raise ValueError(f'Duplicate original function: {key}')
                source[key] = file.read().decode('utf-8')
    if len(source) != expected:
        raise ValueError(f'Expected {expected} original functions, found {len(source)}')
    with audit_file.open(newline='', encoding='utf-8') as handle:
        audit_rows = list(csv.DictReader(handle))
    status = {r['address'].removeprefix('0x').upper(): r['status'] for r in audit_rows}
    if set(status) != set(source):
        raise ValueError('Audit does not match Ghidra corpus (stale or incomplete input)')
    native = {addr for addr, state in status.items() if state == 'native_source'}
    if any(state not in ('native_source', 'forward_only', 'ghidra_only')
           for state in status.values()):
        raise ValueError('Unknown native audit classification')
    graph = {}
    incoming = Counter()
    for addr, body in source.items():
        calls = body.partition('{')[2]
        callees = sorted({c.upper() for c in CALL.findall(calls) if c.upper() in source})
        graph[addr] = callees
        incoming.update(callees)
    rows = []
    for addr in sorted(set(source) - native):
        body = source[addr]
        unresolved = [c for c in graph[addr] if c not in native]
        warning = 'WARNING:' in body or 'halt_baddata' in body
        size = len(body.encode('utf-8'))
        score = 8 * incoming[addr] - 7 * len(unresolved) - size // 160 - 24 * warning
        rows.append({'original_address': '0x' + addr,
                     'status': status[addr],
                     'source_sha256': hashlib.sha256(body.encode()).hexdigest(),
                     'incoming_calls': incoming[addr],
                     'direct_callees': ['0x' + c for c in graph[addr]],
                     'unresolved_callees': ['0x' + c for c in unresolved],
                     'source_bytes': size, 'decompiler_warning': bool(warning),
                     'candidate_score': score,
                     'ready_to_translate': not unresolved and not warning})
    rows.sort(key=lambda r: (not r['ready_to_translate'],
                             -r['candidate_score'], len(r['unresolved_callees']),
                             r['original_address']))
    if limit:
        rows = rows[:limit]
    out.mkdir(parents=True, exist_ok=True)
    for previous in out.glob('batch-*.json'):
        previous.unlink()
    batches = []
    for start in range(0, len(rows), batch_size):
        number = len(batches) + 1
        name = f'batch-{number:03d}.json'
        section = rows[start:start + batch_size]
        data = {'schema': 'care-native-candidate-batch-v1', 'batch': number,
                'status': 'candidates_only', 'functions': section}
        (out / name).write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')
        batches.append({'file': name, 'count': len(section),
                        'ready': sum(x['ready_to_translate'] for x in section)})
    summary = {'schema': 'care-native-batch-plan-v1',
               'original_functions': len(source), 'native_source_entries': len(native),
               'remaining_unverified': len(source) - len(native),
               'selected_candidates': len(rows), 'batch_size': batch_size,
               'batches': batches,
               'disclaimer': 'Candidate batches are NOT compiled, linked, or retail verified.'}
    (out / 'manifest.json').write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(summary, indent=2))
    return summary


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('corpus', type=Path)
    parser.add_argument('audit_csv', type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--batch-size', type=int, default=48)
    parser.add_argument('--limit', type=int, default=240,
                        help='Maximum top candidates (0 means all)')
    parser.add_argument('--expected', type=int, default=1264)
    args = parser.parse_args()
    if args.batch_size < 1 or args.limit < 0 or args.expected < 1:
        parser.error('Invalid size/count')
    prepare(args.corpus, args.audit_csv, args.out, args.batch_size,
            args.limit, args.expected)


if __name__ == '__main__':
    main()

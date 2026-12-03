#!/usr/bin/env python3
"""Focused gate-unit tests; build and CTest steps can be tested without ROM."""
from __future__ import annotations
import json
from pathlib import Path
import sys
import tempfile
import unittest
from run_native_pipeline import attest_compiled_generated, configure_command, execute


class GateExecutionTests(unittest.TestCase):
    def test_full_gate_overrides_cached_diagnostics_and_rom(self):
        cpp = Path('reconstruction-cpp')
        build = Path('build')
        rom = Path('test cartridge.bin')
        synthetic = configure_command(cpp, build, 'Release')
        self.assertIn('-DCARE_DIAGNOSTICS_ONLY=OFF', synthetic)
        self.assertIn('-DBUILD_TESTING=ON', synthetic)
        self.assertIn('-DCARE_RETAIL_ROM:FILEPATH=', synthetic)
        backed = configure_command(cpp, build, 'Debug', rom)
        self.assertIn('-DCARE_RETAIL_ROM:FILEPATH=' + str(rom), backed)
        self.assertIn('-DCMAKE_BUILD_TYPE=Debug', backed)

    def test_success_emits_success_log_and_timing(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            stages = []
            execute('unit', [sys.executable, '-c', "print('gate-ok')"],
                    root, root, stages, {})
            self.assertEqual(stages[0]['exit_code'], 0)
            self.assertGreaterEqual(stages[0]['seconds'], 0)
            self.assertIn('gate-ok', (root / 'unit.log').read_text())

    def test_failure_fails_closed_and_preserves_log(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            stages = []
            with self.assertRaises(RuntimeError):
                execute('fail', [sys.executable, '-c',
                                  "import sys; print('gate-failed'); sys.exit(7)"],
                        root, root, stages, {})
            self.assertEqual(stages[0]['exit_code'], 7)
            self.assertIn('gate-failed', (root / 'fail.log').read_text())


    def test_generated_compilation_proof_success(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            manifest = root / 'manifest.json'
            cpp = root / 'RetailBulkReconstruction.cpp'
            proof = root / 'verified.json'
            manifest.write_text(json.dumps({
                'function_count': 2,
                'functions': [{'address': '0x0113A0'}, {'address': '0x02B858'}]
            }), encoding='utf-8')
            cpp.write_text('Result fn_0113A0() { return {}; }\\n'
                           'Result fn_02B858() { return {}; }\\n', encoding='utf-8')
            result = attest_compiled_generated(manifest, cpp, proof)
            self.assertTrue(result['successful_compilation'])
            self.assertEqual(result['function_count'], 2)
            self.assertEqual(len(result['generated_source_sha256']), 64)
            self.assertEqual(json.loads(proof.read_text())['functions'],
                             [{'address': '0x0113A0'}, {'address': '0x02B858'}])

    def test_generated_proof_rejects_missing_symbols_and_duplicates(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            manifest = root / 'manifest.json'
            cpp = root / 'RetailBulkReconstruction.cpp'
            proof = root / 'verified.json'
            cpp.write_text('Result fn_0113A0() { return {}; }', encoding='utf-8')
            for entries in (
                [{'address': '0x0113A0'}, {'address': '0x02B858'}],
                [{'address': '0x0113A0'}, {'address': '0x0113A0'}],
                [{'address': '0x11NOTA'}]
            ):
                manifest.write_text(json.dumps({'function_count': len(entries),
                                                'functions': entries}), encoding='utf-8')
                with self.assertRaises(ValueError):
                    attest_compiled_generated(manifest, cpp, proof)
                self.assertFalse(proof.exists())



if __name__ == '__main__':
    unittest.main()

#!/usr/bin/env python3
"""Source-only planner unit tests; no cartridge binary or runner is required."""
from __future__ import annotations
import csv
import io
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from plan_native_batches import prepare


class PlannerTest(unittest.TestCase):
    def test_callgraph_sort_and_provenance(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            corpus = root / 'rom.tar.gz'
            bodies = {
                '000001': 'void FUN_000001(void) { FUN_000002(); FUN_000003(); }',
                '000002': 'int FUN_000002(void) { return 4; }',
                '000003': 'void FUN_000003(void) { FUN_000002(); }',
                '000004': 'void FUN_000004(void) { /* WARNING: unresolved */ }',
            }
            with tarfile.open(corpus, 'w:gz') as archive:
                for addr, body in bodies.items():
                    data = body.encode('utf-8')
                    entry = tarfile.TarInfo('functions/' + addr + '.c')
                    entry.size = len(data)
                    archive.addfile(entry, io.BytesIO(data))
            csv_file = root / 'functions.csv'
            with csv_file.open('w', newline='') as stream:
                writer = csv.DictWriter(stream, ['address', 'status'])
                writer.writeheader()
                for addr in bodies:
                    writer.writerow({'address': '0x' + addr,
                                     'status': 'native_source' if addr == '000002'
                                     else 'ghidra_only'})
            result = prepare(corpus, csv_file, root / 'out',
                             batch_size=2, limit=0, expected=4)
            self.assertEqual(result['native_source_entries'], 1)
            self.assertEqual(result['remaining_unverified'], 3)
            self.assertEqual([b['count'] for b in result['batches']], [2, 1])
            batch = json.loads((root / 'out/batch-001.json').read_text())
            self.assertEqual(batch['functions'][0]['original_address'], '0x000003')
            self.assertTrue(batch['functions'][0]['ready_to_translate'])
            self.assertEqual(batch['functions'][1]['unresolved_callees'],
                             ['0x000003'])
            self.assertEqual(batch['status'], 'candidates_only')


if __name__ == '__main__':
    unittest.main()

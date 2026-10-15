#!/usr/bin/env python3
"""Focused gate-unit tests; build and CTest steps can be tested without ROM."""
from __future__ import annotations
from pathlib import Path
import sys
import tempfile
import unittest
from run_native_pipeline import execute


class GateExecutionTests(unittest.TestCase):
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


if __name__ == '__main__':
    unittest.main()

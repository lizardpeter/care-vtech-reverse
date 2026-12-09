#!/usr/bin/env python3
"""Check source accounting without requiring a ROM or compiler."""
from pathlib import Path
import tempfile
import unittest
from native_source_registry import inventory


class NativeSourceRegistryTest(unittest.TestCase):
    def test_definitions_calls_forwarders_and_partial(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            runtime=root/'src/runtime'
            audio=root/'src/audio'
            runtime.mkdir(parents=True)
            audio.mkdir()
            (runtime/'Example.cpp').write_text(
                'Result fn_000001(State&, Args) noexcept { return {}; }\n'
                'Result fn_000002(State&, Args) noexcept;\n'
                'Result wrapper() { return fn_000003(s,a); }\n'
                '// Result fn_000004() { return {}; }\n'
                '/* Result fn_000005() { return {}; } */\n'
                '[[nodiscard]] static Result fn_000006(\n'
                '    State& s, Args a) noexcept { return {}; }\n')
            (runtime/'RetailDelegateBatch.cpp').write_text(
                'Result fn_000007(State&, Args) noexcept { return {}; }\n'
                'Result fn_000008(State&, Args) noexcept;\n')
            (audio/'RetailSamplePlayback.cpp').write_text(
                'Result start_sample_00A572(State&) noexcept { return {}; }\n'
                'Result configure_sample_00A5B6(State&) noexcept;\n'
                'Result allocate_physical_01C578(State&) noexcept { return {}; }\n'
                'Result invented_123456(State&) noexcept { return {}; }\n')
            (audio/'RetailAudioSequences.cpp').write_text(
                'Result tick_sequences_025A33(State&) noexcept { return {}; }\n')
            header=root/'include/care/runtime'
            header.mkdir(parents=True)
            (header/'RetailSceneTransfer.hpp').write_text(
                'inline Quotient divide_02B93D(Word a, Word b) noexcept { return {}; }\n')
            native,forwarded,partial=inventory(root)
            self.assertEqual(set(native),{'000001','000006','00A572','01C578','025A33'})
            self.assertEqual(set(forwarded),{'000007'})
            self.assertEqual(set(partial),{'02B93D'})
            self.assertEqual(native['00A572'],{'RetailSamplePlayback'})
            self.assertNotIn('123456',native)


if __name__=='__main__':
    unittest.main()

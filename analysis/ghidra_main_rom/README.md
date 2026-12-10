# Verified full Ghidra decompiler corpus — Care Bears US 80-092180

**This directory contains an actual Ghidra headless decompilation run, not
the earlier candidate-address scan.**

## Evidence and results

- Input cartridge: `Care Bears - A Lesson in Caring (US) 80-092180`,
  LOW 4 MiB ROM, SHA-1 `a27f105fe32c3bfeb0ac4d745faafe1a12859045`.
- Ghidra version: 11.4.2, language `unsp:LE:16:default`, processor
  `lizardpeter/ghidra-unSP` at `9b32102`: upstream `058b4cc` with the
  subtract carry fixed (C = a >= b; upstream left out the + 1 of
  a + ~b + 1, so JAE read as JA) and DS stepping on `ds:[r++]`/`[r--]`
  at the 16-bit wrap instead of at 0x7FFF/0x8000. With the upstream
  processor this pipeline reproduces the earlier corpus byte for byte;
  with the fix, 189 of the 1,264 functions decompile differently.
- Indirect class/call/bootstrap entrypoints seeded: **1,145 / 1,145
  successfully recognized by Ghidra**.
- Total distinct functions after automatic analysis: **1,264**.
- Ghidra decompiler outcomes: **1,264 completed / 0 reported failures**.
- Raw Ghidra C-like pseudocode: **1,264 .c files**,
  **950,965 bytes**, **41,446 lines**.
- Two processor diagnostics during decompilation:
  p-code constructors could not be resolved at `0x0084F6` and `0x008536`.
  Additionally, 68 pseudocode files contain Ghidra warning comments
  (85 with the upstream processor).
- The Ghidra export has NOT been proven compilable and has NOT been
  verified against retail game behavior. Other unrecognized original
  functions may still exist.
- The HIGH 2 MiB cartridge chip was hash-checked separately but is **not
  mapped in this LOW-only code decompilation**; cross-chip ROM data still
  requires a joint 8 MiB logical-image pass.

## Corpus

`care-ghidra-full-corpus.tar.gz` is **257,288 bytes** and has SHA-256:

`f6d2f02755af2e2b86ccb8a7b3504d9e767826c85637790322c8fd85006a0243`

(The archive is deterministic: sorted names, zero times and owners, `gzip -n`.)

Unpack with:

```bash
mkdir -p analysis/ghidra_main_rom/unpacked
tar -xzf analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz \
  -C analysis/ghidra_main_rom/unpacked
```

Contents: `functions/*.c` (exact decompiler output), `functions.csv`
(per-function original word address and SHA-256), `failures.csv`,
`seed-report.csv` and `manifest.json`.

**Addressing issue corrected**: Ghidra's `toAddr(long)` takes a *byte*
offset while cartridge function addresses and Ghidra display use *16-bit
word* offsets. Seed address creation must use `toAddr(word * 2)`.
Exports must use `getAddressableWordOffset()`, not `getOffset()`.
The initial failed-address conversion project was discarded; the
corpus is from a fresh correctly seeded ROM import.

## Audit

Verification performed before committing:

1. Original LOW/HIGH ROM SHA-1s match expected hashes.
2. Ghidra headless recognized all 1,145 candidate entrypoints after
   correcting byte/word addressing.
3. All 1,264 `functions.csv` entries are unique and have nonempty .c files.
4. SHA-256 of each pseudocode file matches its per-file manifest entry.
5. The aggregate archive hash matches the digest above.

No proprietary ROM chip bytes, only derived decompiler text, are
included in this corpus archive. Do not equate Ghidra success with
fully recovered/recompiled original C++.

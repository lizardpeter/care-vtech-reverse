# Ghidra workflow


## Full headless decompilation corpus pipeline

A reproducible full candidate-entrypoint pass is now implemented in
[\`FULL_PASS.md\`](FULL_PASS.md), using
[\`run_full_headless.sh\`](run_full_headless.sh),
[\`SeedCareFunctions.py\`](SeedCareFunctions.py), and
[\`ExportCareFull.py\`](ExportCareFull.py). It verifies the original LOW
chip hash, seeds all recovered class method entrypoints plus reachable direct
call targets, writes **actual Ghidra decompiler text** per successfully
translated function, preserves failures, and reconciles seed coverage.

**Execution state:** toolchain installation is not available in this analysis
environment, so the full Ghidra decompiler export has not yet been produced.
A local independent verified-ROM inventory recovered 95 descriptors, 645
distinct class methods, 649 class/bootstrap entries, and 1,145 conservative
entrypoint candidates. This is an input list, **not 1,145 decompiled C
functions**. ROM bytes and Ghidra projects containing them remain untracked.

## Processor module

Use [`lizardpeter/ghidra-unSP`](https://github.com/lizardpeter/ghidra-unSP) at `9b32102`, a fork of [`SamuelWAnderson45/ghidra-unSP`](https://github.com/SamuelWAnderson45/ghidra-unSP) with the subtract carry and DS stepping fixed (`docs/VERIFICATION.md`). Its language definition is:

```text
unsp:LE:16:default
```

The upstream module is incomplete, especially around some instruction revisions, segmented addresses, and decompiler quality. Treat pseudocode as an aid rather than an authority.

## Recommended imports

Two useful projects/views are:

1. **LOW-only code view** — import the 4 MiB LOW chip as raw binary using µ'nSP little-endian language. This makes raw offsets easy to cross-check against the documentation here.
2. **Logical cartridge view** — assemble the 8 MiB image with `tools/assemble_rom.py`, then import it for cross-chip data references.

µ'nSP is word-addressed. A raw byte offset in LOW is normally twice the CPU word address. The reset target is:

```text
word address 0x00AFEC
LOW byte offset 0x015FD8
```

Use `tools/unsp_vectors.py` and `tools/unsp_calls.py` as independent checks on Ghidra's analysis.

## Naming strategy

Do not auto-name functions solely from numeric proximity or decompiler guesses. Promote a name when one of these is available:

- clear hardware-register behavior (PPU/SPU/I/O);
- multiple callers establish a stable contract;
- a table/xref ties the routine to a known audio/graphics/gameplay object;
- runtime debugger behavior confirms it;
- repeated structure proves a common engine service.

Keep uncertain names prefixed or documented as hypotheses until confirmed.

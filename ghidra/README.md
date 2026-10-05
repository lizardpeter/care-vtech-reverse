# Ghidra workflow

## Processor module

Use the external [`ghidra-unSP`](https://github.com/SamuelWAnderson45/ghidra-unSP) processor module. Its language definition is:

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

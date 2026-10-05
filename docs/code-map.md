# Executable map and first CFG pass

The cartridge is word-addressed µ'nSP code. All addresses below are CPU word addresses unless explicitly labeled as byte offsets.

## Confirmed early routines

### 0x8009 (byte 0x10012)

Coherent initialization callback. It:

- clears low-RAM state at 0x00fb..0x0109
- copies initialized words from ROM-side address 0x8756 into RAM beginning around 0x0136
- clears RAM blocks
- stores control values including 0x8001
- executes `int fiq,irq`
- returns with `retf`

The nine words before it at byte 0x10000 are still being treated as header/callback metadata until the boot ABI is proven.

### 0x8056 (byte 0x100ac)

This is the first substantial post-initialization path found immediately after the callback above. Starting only from 0x8009 and 0x8056, conservative recursive control-flow traversal discovers:

- 1,069 instruction starts
- 25 direct function/call targets
- 29 `retf` exits
- code targets extending through word 0x2b21a / byte 0x56434

The large address jump is real: the early code directly calls helpers much farther into the front executable region.

## Direct-call-assisted recovery

A second pass scans word addresses `0x8000..0x2b2ff` for valid far-`call` encodings whose targets also fall in that region, then uses those direct targets as additional CFG seeds.

Current result:

- 527 initial seeds (bootstrap entries + static direct-call targets)
- 48,243 recovered instruction starts
- 547 discovered function/call targets after recursion
- 4,959 recovered control-flow edges
- 585 `retf` exits
- 2 `reti` exits
- one path terminating in zero padding
- recovered span: byte `0x10012..0x57678`

This is not yet a final “547 functions” claim. It is a strong first function-boundary census. The direct-call seeding pass can include false positives from embedded tables, while indirect dispatch can omit real functions.

## Highest-reference direct-call targets in the first pass

| word | byte | direct references |
|---:|---:|---:|
| 0x17518 | 0x2ea30 | 327 |
| 0x1c278 | 0x384f0 | 211 |
| 0x258ea | 0x4b1d4 | 131 |
| 0x0f525 | 0x1ea4a | 131 |
| 0x0dff9 | 0x1bff2 | 125 |
| 0x0f23f | 0x1e47e | 121 |
| 0x21338 | 0x42670 | 102 |
| 0x0f330 | 0x1e660 | 97 |
| 0x26e30 | 0x4dc60 | 95 |
| 0x0ef45 | 0x1de8a | 92 |

These are high-value naming targets because they are likely common engine/runtime helpers.

A first inspection already shows normal compiled-C style prologues and stack-frame access. For example 0x17518 is a very small helper operating on two pointed values, while 0x0dff9 is a thin wrapper around 0x0de9c. The larger 0x0ef45/0x0f23f/0x0f330 family indexes fixed-stride tables around low RAM addresses 0x0655..0x0660 and is likely part of an object/resource-management subsystem.

## Reproduction

```bash
python tools/build_rom.py roms/LOW.bin roms/HIGH.bin build/care_bears_8m.bin

python tools/unsp_cfg.py \
  build/care_bears_8m.bin \
  --scan-calls 0x8000:0x2b300 \
  -o analysis/cfg.json
```

The CFG tool intentionally focuses on instruction sizing and control flow. Full textual disassembly/decompilation will use the Ghidra µ'nSP processor model plus game-specific labels recovered here.

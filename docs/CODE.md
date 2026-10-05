# µ'nSP code map

## CPU and addressing

V.Smile uses a SunPlus SPG24x SoC with a 16-bit µ'nSP CPU. µ'nSP instructions and data are word-addressed; raw cartridge dumps are stored as little-endian 16-bit words.

For LOW:

```text
raw_byte_offset = word_address * 2
```

The architecture can address a larger segmented word space, so far `call`/`goto` targets may include segment bits above the low 16-bit address.

## Cartridge-resident vector table

The cartridge contains a populated vector table at µ'nSP word addresses `0xFFF6–0xFFFF`. MAME notes that many V.Smile games carry spare copies of system BIOS code inside the cartridge, so these vectors are useful executable landmarks but are **not yet claimed to be the game's primary boot ABI**:

| vector | vector word | target word | LOW raw byte |
|---|---:|---:|---:|
| FIQ | `0xFFF6` | `0x00AF51` | `0x015EA2` |
| RESET | `0xFFF7` | `0x00AFEC` | `0x015FD8` |
| IRQ0 | `0xFFF8` | `0x00AEC5` | `0x015D8A` |
| IRQ1 | `0xFFF9` | `0x00AE99` | `0x015D32` |
| IRQ2 | `0xFFFA` | `0x00AE99` | `0x015D32` |
| IRQ3 | `0xFFFB` | `0x00AF1F` | `0x015E3E` |
| IRQ4 | `0xFFFC` | `0x00AF1A` | `0x015E34` |
| IRQ5 | `0xFFFD` | `0x00AF3C` | `0x015E78` |
| IRQ6 | `0xFFFE` | `0x00AE99` | `0x015D32` |
| IRQ7 | `0xFFFF` | `0x00AE9A` | `0x015D34` |

`tools/unsp_vectors.py` reproduces this table directly from LOW.

The routine reached by the cartridge-resident RESET vector, `0x00AFEC`, immediately writes the `0x3Dxx` I/O register range, consistent with low-level SPG24x hardware initialization and therefore also consistent with the spare-BIOS explanation. Separately, LOW byte `0x10012` / word `0x8009` begins a cartridge initialization routine after a nine-word header/table; that remains the stronger game/cartridge entry candidate.

## Direct-call census

Scanning only the current high-confidence executable ranges produces:

- **4,048** direct far-call sites
- **544** distinct direct call targets
- **60** direct far-goto sites
- **48** distinct direct goto targets

The hottest call targets are useful anchors for identifying shared engine/runtime services:

| target word | LOW byte | direct callers |
|---:|---:|---:|
| `0x017518` | `0x02EA30` | 321 |
| `0x01C278` | `0x0384F0` | 207 |
| `0x02BB0B` | `0x057616` | 133 |
| `0x00DFF9` | `0x01BFF2` | 129 |
| `0x0258EA` | `0x04B1D4` | 128 |
| `0x00F525` | `0x01EA4A` | 125 |
| `0x00F23F` | `0x01E47E` | 122 |
| `0x021338` | `0x042670` | 105 |
| `0x00F330` | `0x01E660` | 98 |
| `0x00EF45` | `0x01DE8A` | 93 |

These names remain numeric until their semantics are proven by callers, hardware accesses, or runtime behavior.

## Hardware-register landmarks

Useful SPG2xx ranges while naming functions:

- `0x2800–0x28FF`: PPU/video registers
- `0x2900–0x2AFF`: scroll RAM
- `0x2B00–0x2BFF`: palette RAM
- `0x2C00–0x2FFF`: sprite RAM
- `0x3000–0x37FF`: SPU/audio registers
- `0x3D00–0x3EFF`: I/O/peripheral registers

These are **word addresses** in the CPU data address space, not raw ROM offsets.

## Ghidra

The external `ghidra-unSP` processor module is currently the most practical way to obtain decompiler output. Its language ID is `unsp:LE:16:default`.

See [`../ghidra/README.md`](../ghidra/README.md) for setup notes. Because this cartridge uses segmented/far pointers and Ghidra's µ'nSP support is incomplete, decompiler output should be treated as evidence, not ground truth. The reproducible scanners in this repository intentionally preserve exact word and byte addresses so results can be cross-checked against emulation/debugger traces.

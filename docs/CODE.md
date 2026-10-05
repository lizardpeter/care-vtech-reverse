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

Scanning the current high-confidence executable ranges, now extended through byte `0x057800` so the late bootstrap at `0x2B9A5` is included, produces:

- **4,088** direct far-call sites
- **561** distinct direct call targets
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
| `0x021338` | `0x042670` | 106 |
| `0x00F330` | `0x01E660` | 99 |
| `0x00EF45` | `0x01DE8A` | 93 |

These names remain numeric until their semantics are proven by callers, hardware accesses, or runtime behavior.

## Hardware-xref semantic recovery

The CFG now recognizes the ROM's common bounded computed-switch idiom (`add rN, #table ; load pc, [rN]`) and recovers **29 reachable jump tables**. It also treats unresolved computed PC loads and pop-to-PC transfers as real control-flow boundaries. The current walk stops at **616 unresolved indirect transfers** instead of incorrectly decoding their following bytes as sequential code.

With direct-call seeds extended through the real late code tail, the recursive CFG now reaches **48,598 instruction starts** from **566 function/call seeds**.

A direct-memory hardware-xref pass over that corrected CFG finds **148 functions** with at least one proven direct SPG2xx hardware/RAM access, totaling **679 direct hardware xrefs**. Indirect hardware accesses and arbitrary dynamic indirect branches are still excluded, so these remain conservative lower bounds.

Current direct-xref totals are:

- 56 video-register references
- 6 palette-RAM references
- 6 sprite-RAM references
- 44 SPU/audio references
- 567 I/O/peripheral references

These xrefs have already turned several anonymous functions into strong semantic anchors:

| word | LOW byte | current name | evidence |
|---:|---:|---|---|
| `0x1A107` | `0x3420E` | `fill_words` | tight counted word-store loop |
| `0x1A07A` | `0x340F4` | `page1_layer_setup` | programs Page 1 scroll/attributes/control and uploads layer data |
| `0x1A145` | `0x3428A` | `graphics_subsystem_init` | clears scroll RAM, initializes pages, enables sprites, sets Page 1/Page 2/Sprite segment registers |
| `0x1A266` | `0x344CC` | `page2_layer_setup` | programs Page 2 scroll/attributes/control |
| `0x1A10F` | `0x3421E` | `load_palette_256` | copies 256 words from a far source to palette RAM at `0x2B00` |
| `0x1A388` | `0x34710` | `palette_set_transparency_bit` | ORs bit 15 into one indexed palette entry |
| `0x1A396` | `0x3472C` | `palette_write_entry` | writes one supplied 16-bit palette word |
| `0x1A3A4` | `0x34748` | `disable_page1` | clears enable bit 3 in Page 1 control |
| `0x1A3B5` | `0x3476A` | `disable_page2` | clears enable bit 3 in Page 2 control |
| `0x1A60E` | `0x34C1C` | `read_far_word` | loads segment state and reads one word through DS |
| `0x24393` | `0x48726` | `sprite_ram_tail_service` | direct writes to `0x2FFC..0x2FFF` |
| `0x28C63` | `0x518C6` | `palette_ram_reader` | direct reads from `0x2B31..0x2B36` |

The startup BIOS/VTech-intro resource interpreter at `0x159B3` is documented separately in [`SCRIPT_VM.md`](SCRIPT_VM.md). Call-chain analysis shows it is a system-ROM compatibility path, not yet a Care Bears activity VM. Re-run the direct-xref pass with `tools/unsp_hw_xrefs.py`.

## Hardware-register landmarks

Useful SPG2xx ranges while naming functions:

- `0x2800–0x28FF`: PPU/video registers
- `0x2900–0x2AFF`: scroll RAM
- `0x2B00–0x2BFF`: palette RAM
- `0x2C00–0x2FFF`: sprite RAM
- `0x3000–0x37FF`: SPU/audio registers
- `0x3D00–0x3EFF`: I/O/peripheral registers

These are **word addresses** in the CPU data address space, not raw ROM offsets.

## Runtime object/class framework

The game uses a data-driven class/event framework centered on object creation at `0x212CC`. Static validation now recovers **95 class descriptor records**, **81 direct object-creation calls**, **74 constant-descriptor creation sites**, and **36 distinct directly instantiated classes**. Constructors and event handlers are reached through far-function slots and `pop sr,pc` context transfers, so direct-call-only analysis substantially undercounts real gameplay control flow.

The top-level bootstrap at `0x2B9A5` calls `0x2405D`, creates descriptor `0xBB62`, and then enters `0x240CA`. Mode-driven object creation is recovered from the 39-entry registry at `0x2C9B4`; mode `0x05` constructs the five-choice Learning Adventure selector `0xB448`. See [`RUNTIME_OBJECTS.md`](RUNTIME_OBJECTS.md), [`MODE_REGISTRY.md`](MODE_REGISTRY.md), and the class/mode tools.

## Ghidra

The external `ghidra-unSP` processor module is currently the most practical way to obtain decompiler output. Its language ID is `unsp:LE:16:default`.

See [`../ghidra/README.md`](../ghidra/README.md) for setup notes. Because this cartridge uses segmented/far pointers and Ghidra's µ'nSP support is incomplete, decompiler output should be treated as evidence, not ground truth. The reproducible scanners in this repository intentionally preserve exact word and byte addresses so results can be cross-checked against emulation/debugger traces.

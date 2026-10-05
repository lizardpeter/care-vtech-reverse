# Initial reverse-engineering findings

## Dump and physical layout

The supplied files exactly match the known USA dump of **Care Bears: A Lesson in Caring, VTech 80-092180**.

MAME's V.Smile software list places the files in one logical 8 MiB cartridge region:

- `LOW.bin`: 4 MiB at `0x000000`
- `HIGH.bin`: 2 MiB at `0x400000`
- `0x600000..0x7fffff`: unpopulated in this revision

This confirms that LOW and HIGH are two chips of one complete game, not separate game episodes.

## CPU / word format

The V.Smile driver uses the SunPlus **SPG24x** SoC. Its CPU core is the 16-bit **µ'nSP** architecture.

The cartridge bytes decode coherently when interpreted as **little-endian 16-bit µ'nSP words**. This also matches the public Ghidra µ'nSP processor definition (`unsp:LE:16:default`).

Byte offsets and CPU word addresses therefore differ by a factor of two:

`word_address = byte_offset / 2`

## First executable landmark

The first `0x10000` bytes of the LOW ROM are zero.

At byte `0x10000` there are nine words of header/table-like data, followed by a coherent routine beginning at:

- byte offset: **`0x10012`**
- µ'nSP word address: **`0x8009`**

The routine performs recognizable startup work:

- zeros several low-RAM globals
- copies initialized words from ROM address `0x8756` into RAM
- clears additional RAM ranges
- installs/initializes several control values
- enables FIQ + IRQ
- returns with `retf`

This is strong evidence that `0x8009` is a BIOS-invoked cartridge initialization callback or equivalent early startup entry. The exact V.Smile cartridge boot ABI still needs to be named from further evidence.

Immediately after that routine, byte `0x100AC` / word `0x8056` begins another substantial executable path. Recursive control-flow traversal from this point reaches cartridge code at least as far as:

- word `0x2B21A`
- byte `0x56434`

So the front of LOW ROM is a genuine code-heavy region, not merely compressed asset data.

## Static call census

A first pass over the code-heavy front region found:

- 4,185 words matching the µ'nSP far-`call` encoding
- 3,787 of those point back inside the scanned cartridge region
- 526 distinct internal call targets

These numbers are deliberately labeled a **census**, not a final function count. Static scanning can count call-looking words embedded in data, and indirect calls/jump tables can hide real functions. The next phase is recursive CFG recovery plus data/code classification.

## Large empty ranges in the populated 6 MiB

Exact zero runs of at least 4 KiB currently observed:

| start | end (exclusive) | length |
|---:|---:|---:|
| `0x000000` | `0x010000` | `0x010000` |
| `0x05AD9B` | `0x090001` | `0x035266` |
| `0x1018FD` | `0x200014` | `0x0FE717` |
| `0x408000` | `0x435E66` | `0x02DE66` |

These gaps divide the cartridge into several strong resource/code zones.

## Preliminary region interpretation

This is intentionally conservative until references from code confirm each format.

- `0x010000..~0x057000`: executable-heavy µ'nSP code with embedded tables/data
- `~0x057000..0x05AD9A`: mixed data following the main front code region
- `0x090001..0x1018FC`: structured low/medium-entropy resource data
- `0x200014..0x3FFFFF`: large low/medium-entropy resource region, likely graphics/tables and related game assets
- `0x400000..0x407FFF`: small HIGH-chip structured area
- `0x435E66..0x5FFFFF`: very high-entropy media/resource region; likely compressed or encoded audio/visual content, to be identified from the game code rather than guessed

## External architecture references

Useful public projects for cross-checking the hardware/ISA:

- MAME: V.Smile driver, cart slot and SPG24x implementation
- RebeccaRGB/unununium: µ'nSP emulator/disassembler
- SamuelWAnderson45/ghidra-unSP: Ghidra µ'nSP processor module
- MooglyGuy/unsp: V.Smile/SPG reverse-engineering notes

The repository will not depend on undocumented guesses where executable cross-references can establish the answer.

## Next reverse targets

1. Recover all directly reachable code and function boundaries.
2. Identify the cartridge header/callback table at `0x10000`.
3. Label SPG24x MMIO and BIOS calls.
4. Find resource loader functions and use their references to define asset tables.
5. Decode graphics/palettes/tilemaps/sprites.
6. Identify speech/music/SFX banks and codecs.
7. Reconstruct scenes, activity state machines, UI, input and scoring logic.
8. Produce per-function pseudocode and a full asset manifest.

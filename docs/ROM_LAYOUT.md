# ROM layout — 92180 US two-chip cartridge

## Physical dump

The cartridge has two ROM chips, represented by the MAME-style `LOW` and `HIGH` dumps.

| logical cartridge byte range | physical source | size | notes |
|---|---|---:|---|
| `0x000000–0x3FFFFF` | LOW | 4 MiB | executable, tables, and large graphics/data banks |
| `0x400000–0x5FFFFF` | HIGH | 2 MiB | small graphics bank, music/instruments, voices/SFX |
| `0x600000–0x7FFFFF` | unpopulated | 2 MiB | no physical ROM chip; `build_rom.py` pads this analysis image with zeroes by default |

The CPU is word-addressed. Divide logical byte addresses by two for µ'nSP word addresses.

## LOW occupancy map

The current classification is intentionally conservative:

| LOW raw byte range | classification | confidence |
|---|---|---|
| `0x000000–0x00FFFF` | zero / unused | high |
| `0x010000–0x05FFFF` | bootstrap, executable code, code-adjacent tables | high overall; mixed pockets exist |
| `0x060000–0x08FFFF` | zero / unused | high |
| `0x090000–0x10FFFF` | structured data / asset tables / graphics-related data | high as data, semantics in progress |
| `0x110000–0x1FFFFF` | zero / unused | high |
| `0x200000–0x3FFFFF` | major packed graphics/data bank | high as asset data, exact boundaries in progress |

The strongest executable subranges currently used by the call-graph scanner are:

- `0x010000–0x010FFF`
- `0x014000–0x01EFFF`
- `0x020000–0x02DFFF`
- `0x030000–0x056FFF`

They deliberately omit mixed/data-heavy areas rather than inflating code coverage with false instructions.

## HIGH occupancy map

| HIGH raw byte range | classification | notes |
|---|---|---|
| `0x000000–0x007FFF` | graphics-like packed data | coherent image structure is visible under raw/indexed rendering |
| `0x008000–0x035E65` | zero / unused | large gap |
| `0x035E66–0x06F22F` | instruments/sample objects + ToneMaker + related music data | 35 instrument objects discovered |
| `0x06F230–0x07C697` | 27 SunMidi/SunMidiAr sequences | boundaries recovered from the game's own pointer table |
| `0x07C698–0x1FFFFF` | 298 voice/SFX objects | final object reaches essentially the end of HIGH |

See `AUDIO.md` for exact audio-table details.

## Why LOW/HIGH are not “part 1 / part 2”

They are physical chips participating in one cartridge address space. The game is not divided into independently playable halves. `build_rom.py` validates the exact known-good hashes before reconstructing the logical image.

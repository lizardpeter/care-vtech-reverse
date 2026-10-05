# care-vtech-reverse

Reverse engineering of **VTech V.Smile – Care Bears: A Lesson in Caring (USA, 80-092180)**.

The retail cartridge is a two-ROM-chip title. The original ROM bytes are **not** stored in this repository. Put your own dumps in a local `roms/` directory.

## Verified dump

| chip | size | cartridge offset | CRC32 | SHA-1 |
|---|---:|---:|---|---|
| LOW | 0x400000 | 0x000000 | f0f2bd0f | a27f105fe32c3bfeb0ac4d745faafe1a12859045 |
| HIGH | 0x200000 | 0x400000 | ffb5790d | f84a8af1859e8f749856c3293f5d2fb01a7c1449 |

MAME defines an 8 MiB V.Smile software-list region for this cartridge: LOW at `0x000000`, HIGH at `0x400000`, with the remaining `0x600000..0x7fffff` unpopulated.

## Architecture

V.Smile uses the SunPlus/GeneralPlus **SPG24x** family with a 16-bit **µ'nSP** CPU. The program words in these dumps decode as little-endian µ'nSP words.

Current verified reverse-engineering notes are in [docs/initial-findings.md](docs/initial-findings.md).

## Tools

```bash
python tools/build_rom.py roms/LOW.bin roms/HIGH.bin build/care_bears_8m.bin
python tools/rom_report.py roms/LOW.bin roms/HIGH.bin -o analysis/rom_report.json
```

The tools validate the known retail dump, reproduce the cartridge address layout, profile occupancy/entropy, and identify the first executable areas without checking ROM data into Git.

## Goal

The end state is a source-backed reverse of the complete title:

- executable code and control flow
- hardware/BIOS interfaces
- game state and scene logic
- controller/input handling
- graphics, palettes, sprites/tilemaps and animation
- fonts and text
- music, speech and sound effects
- resource tables and compression
- all Learning Adventure and Learning Zone activities

All findings should be reproducible from a user-supplied original dump.

# Care Bears: A Lesson in Caring (V.Smile) reverse engineering

Reproducible reverse-engineering notes and tools for the US VTech V.Smile cartridge **Care Bears: A Lesson in Caring**, product **80-092180 / 92180**.

The verified two-chip cartridge dump is kept in [`rom/`](rom/) (this repository is private). CI assembles it with `tools/build_rom.py`, which checks the hashes below, and runs the cartridge-backed tests against it.

| chip | size | CRC32 | SHA-1 |
|---|---:|---|---|
| LOW | 4 MiB | `f0f2bd0f` | `a27f105fe32c3bfeb0ac4d745faafe1a12859045` |
| HIGH | 2 MiB | `ffb5790d` | `f84a8af1859e8f749856c3293f5d2fb01a7c1449` |

The hashes match the known-good MAME software-list dump.

## Status

The game runs natively from its own reset code: `STATUS.md` has the count of
functions proven against the cartridge and `docs/VERIFICATION.md` how.

| | what | program |
|---|---|---|
| [`src/`](src/) | the original game in C++, its bugs included | `care_game_windows` |
| [`enhanced/`](enhanced/) | the same with fixes, WASD, gamepads, own keys, full screen | `care_bears_windows` |
| [`enhanced-rust/`](enhanced-rust/) | the enhanced game in Rust with wgpu, for desktops and the web | `care-bears`, web page |

`records/patches.tsv` lists what the enhanced ones change.
[`docs/native/windows.md`](docs/native/windows.md) and
[`enhanced-rust/README.md`](enhanced-rust/README.md) say how to play.

## Current reverse-engineering status

The first structural pass is already well beyond simple file carving:

- physical two-chip cartridge layout reconstructed into the 8 MiB logical cartridge window;
- V.Smile / SunPlus SPG24x / 16-bit µ'nSP execution model established;
- cartridge-resident FIQ/reset/IRQ vector table recovered; its RESET target is word `0x00AFEC`, while the stronger cartridge initialization candidate remains word `0x008009` after the header at LOW `0x10000`;
- high-confidence executable ranges mapped in LOW;
- direct far-call graph census: **4,088 calls to 561 distinct targets** in the currently classified code ranges;
- complete audio object census in HIGH: **35 instrument/sample objects + 298 voice/SFX objects + one ToneMaker object**;
- the game's own audio lookup tables recovered from LOW;
- **27 SunMidi/SunMidiAr sequences** delimited exactly and now fully structurally parsed with **zero unknown words**;
- the 298-entry voice table resolves one-for-one to every discovered voice/SFX object;
- the segmented instrument table resolves all 35 instrument/sample objects plus ToneMaker;
- all 298 voice/SFX object boundaries are now proven from their own headers and a direct standard-IMA WAV decoder is included;
- SPG2xx graphics format notes and a generic packed-tile renderer are included for the ongoing graphics pass;
- the corrected CFG now recovers **29 bounded computed switch tables**, reaches **48,598 instruction starts**, stops cleanly at **616 unresolved indirect transfers**, and direct hardware-xref recovery identifies **148 functions / 679 direct SPG2xx hardware references**;
- a **14-opcode BIOS/VTech-intro resource VM** at word `0x159B3` is decoded, including its `TV 1.0` system-ROM compatibility selection; this is now explicitly separated from Care Bears gameplay code;
- LOW `0x200000` is confirmed as a native **4-bpp 8×8 packed graphics bank**, and repeated descriptors in the `0x090000` data bank point directly into it;
- all **39 runtime modes now map directly to their own resource block** through the 39-entry `0xADA7` pointer table; the resource loader proves this table is indexed by public mode ID;
- the per-mode resource blocks contain **763 validated serialized objects** across two loader sections: 287 `0x4443` objects and 476 `0x4643` objects; ordinary records now have proven resource/type ID and X/Y placement fields;

- **95 validated runtime class descriptors** recovered, with 81 direct object-creation sites; 74 constant-descriptor sites and 36 distinct directly instantiated classes are recovered, plus data-driven construction through the mode/factory tables;
- the root runtime has a proven **39-entry mode registry** (`0x00..0x26`) and zero-terminated per-mode object spawn lists;
- mode `0x05` spawns class `0xB448`, a proven **five-choice Learning Adventure selector** whose five selections route into five distinct gameplay-mode families;
- class `0xB4D4`, previously suspected to be a nine-game wrapper, is now proven to be a reusable **menu/navigation controller**, and that earlier interpretation has been retired;
- all **nine retail learning activities** are now tied to runtime mode families: Friend `0x0A`, Share `0x0B/0x0C`, Tenderheart `0x0E`, Bedtime `0x0D`, Funshine `0x06/0x08`; Alphabet `0x12`, Number Matching `0x18/0x19`, Shape Sorter `0x14..0x17`, Color Champion `0x13`, with multiple mappings independently confirmed by exact Easy/Difficult target counts;
- **per-activity state analysis** now names core objective variables including Friend `0x0028/0x002A`, Bedtime `0x0057`, Funshine `0x0020`, and Color Champion `0x0033`, and exposes Share Bear's previously hidden dynamic `B500` gameplay objects;
- the persistent state word `0x21FD` is substantially decoded: bit `0x0001` = difficulty, bit `0x0002` = **two-player flag**, bit `0x0004` = **music enabled**, bits `0x0008..0x0080` = the five Adventure completion flags, and bit `0x0100` enables Continue;
- mode `0x25` is now proven to be a **hidden audio/sound test**, entered from the main menu through secret event `0x2108`; its first audition row is exactly 27 IDs (`0x8000..0x801A`), matching the 27 recovered SunMidi/SunMidiAr streams;
- the **shared runtime event protocol** is now partially named from code: update tick, full mode-load/unload lifecycle, **audio-slot released**, activate/deactivate, mode-enter, OK, Quit, Help, ABC/Learning Zone, directional input, input release, and the hidden-test gesture; `0x2034` is narrowed to a targeted object/resource command bus, and the event analyzer now inventories direct sender sites for unresolved IDs;
- the **C++26 reconstruction is now compiling and tested**, with typed runtime modes/events, the proven five-event mode-transition lifecycle, persistent settings/progress, rating flow, proven activity rules, and per-activity state models including recovered Learning Zone multiplayer behavior;

The source-level work has now begun with a **compilable C++26 faithful reconstruction** under [`src/`](src/) and [`include/`](include/); the Rust version is in [`enhanced-rust/`](enhanced-rust/). See [`docs/RECONSTRUCTION_TARGETS.md`](docs/RECONSTRUCTION_TARGETS.md).

This is an active whole-cartridge reverse-engineering project. “Mapped” above means the structure and pointers are established; it does not yet mean every gameplay routine, sequence command, graphic asset, or data table has a final semantic name.

## Verification

The reconstruction is checked against the cartridge's own code by a µ'nSP
interpreter and differential tests: see [`docs/VERIFICATION.md`](docs/VERIFICATION.md)
and [`STATUS.md`](STATUS.md) (generated from `records/functions.tsv`). Rules for
working in the repository are in [`AGENTS.md`](AGENTS.md).

## Quick start

```bash
python tools/build_rom.py \
  "rom/Care Bears - A Lesson in Caring 92180(US) [TWO CHIP] LOW.bin" \
  "rom/Care Bears - A Lesson in Caring 92180(US) [TWO CHIP] HIGH.bin" \
  build/care.bin

python tools/scan_rom.py "rom/...LOW.bin" > build/low_scan.json
python tools/scan_rom.py "rom/...HIGH.bin" > build/high_scan.json
python tools/unsp_vectors.py "rom/...LOW.bin"
python tools/unsp_calls.py "rom/...LOW.bin" > build/calls.json
python tools/unsp_hw_xrefs.py "rom/...LOW.bin" -o build/hardware_xrefs.json
python tools/class_descriptors.py "rom/...LOW.bin" -o build/classes.json
python tools/mode_registry.py "rom/...LOW.bin" -o build/modes.json
python tools/menu_configs.py "rom/...LOW.bin" -o build/menu_configs.json
python tools/object_tables.py "rom/...LOW.bin" -o build/object_tables.json
python tools/mode_resources.py "rom/...LOW.bin" -o build/mode_resources.json
python tools/class_graph.py "rom/...LOW.bin" -o build/class_graph.json
python tools/activity_state_map.py "rom/...LOW.bin" -o build/activity_state.json
python tools/hidden_audio_test.py "rom/...LOW.bin" -o build/hidden_audio_test.json
python tools/event_vocabulary.py "rom/...LOW.bin" -o build/event_vocabulary.json
python tools/map_audio_tables.py "rom/...LOW.bin" "rom/...HIGH.bin" > build/audio_tables.json
python tools/extract_sequences.py "rom/...LOW.bin" "rom/...HIGH.bin" --out build/sequences
python tools/extract_audio.py "rom/...HIGH.bin" --out build/audio_objects
```

For graphics exploration, `tools/render_tiles.py` can render raw SPG2xx 2/4/6/8-bpp tile data to a portable PGM image without external dependencies.

## Documentation

- [`docs/ROM_LAYOUT.md`](docs/ROM_LAYOUT.md) — cartridge mapping and occupied regions
- [`docs/CODE.md`](docs/CODE.md) — µ'nSP code map, vectors, calls, and Ghidra workflow
- [`docs/AUDIO.md`](docs/AUDIO.md) — audio formats, complete object census, and recovered tables
- [`docs/GRAPHICS.md`](docs/GRAPHICS.md) — SPG2xx packed graphics model and current asset-bank findings
- [`docs/SCRIPT_VM.md`](docs/SCRIPT_VM.md) — decoded BIOS/VTech-intro resource bytecode and compatibility path
- [`docs/RUNTIME_OBJECTS.md`](docs/RUNTIME_OBJECTS.md) — object creation, class descriptors, constructors/destructors, and event handlers
- [`docs/MODE_REGISTRY.md`](docs/MODE_REGISTRY.md) — 39-entry runtime registry, menus, and mode-driven object spawning
- [`docs/GAME_FLOW.md`](docs/GAME_FLOW.md) — resolved menu flow and all nine activity-to-mode mappings
- [`docs/ACTIVITY_INTERNALS.md`](docs/ACTIVITY_INTERNALS.md) — per-activity controllers, counters, globals, and event-flow reverse
- [`docs/OBJECT_TABLES.md`](docs/OBJECT_TABLES.md) — serialized object/factory lists
- [`docs/MODE_RESOURCES.md`](docs/MODE_RESOURCES.md) — exact mode-to-resource-block and per-mode object manifests
- [`docs/HIDDEN_AUDIO_TEST.md`](docs/HIDDEN_AUDIO_TEST.md) — secret main-menu trigger and recovered three-row sound-test namespaces
- [`docs/EVENTS.md`](docs/EVENTS.md) — named controller/lifecycle events and unresolved event census
- [`docs/REFERENCES.md`](docs/REFERENCES.md) — public architecture/emulation references

Generated analysis metadata for this exact dump lives under `analysis/92180-us/`. Extracted payloads (audio, images, build output) are not committed; they are regenerated from `rom/`.

## Address conventions

µ'nSP code addresses are **16-bit word addresses**. A LOW-chip raw byte offset is normally `word_address * 2`. HIGH-chip pointers are also stored as µ'nSP word addresses in the cartridge address space; the analysis tools convert them back to offsets relative to the HIGH chip when reporting assets.

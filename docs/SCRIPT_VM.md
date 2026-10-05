# BIOS/VTech-intro resource script VM

A compact scene/resource bytecode interpreter has been identified at µ'nSP word **`0x159B3`** (LOW byte **`0x2B366`**).

This is a real resource bytecode interpreter, but follow-up call-chain analysis shows it belongs to the **startup/system-ROM compatibility path**, not yet to the Care Bears activity scripts. Its only direct call is inside the one-time startup wrapper at `0x15980`. The surrounding code reads the V.Smile system ROM through DS segment `0x3F`, and `0x157CC` explicitly validates the firmware signature **`TV 1.0`** before selecting between two resource-loader paths.

The VM reads 16-bit words through the far-memory helper at `0x1A60E`, dispatches commands `1..14`, and stops on `0xFFFF`. The graphics/palette primitives it calls are still valuable shared-engine anchors, but this VM must not be used as evidence for the game's nine activities without a separate game-code call path.

The names below distinguish proven effects from still-open semantics.

| opcode | confidence | observed behavior |
|---:|---|---|
| `0x0001` | high | Read palette ID, call `0x1A10F` to load 256 palette words, then read palette-entry indices until `0xFFFF` and call `0x1A388` to set bit 15 on each selected entry. |
| `0x0002` | high | Read palette index + value and call `0x1A396`; writes one palette entry. |
| `0x0003` | medium-high | Call `0x15ED5`, which drives a 256-entry RGB555 transition path through `0x1A360`. Exact transition direction/name is still open. |
| `0x0004` | medium-high | Call `0x15F4C`, which drives the second 256-entry RGB555 transition path through `0x1A2E3`. |
| `0x0005` | high | Configure Page 2 through `0x1A266`; a `0xFFFF` parameter instead calls `0x1A3B5` to disable Page 2. |
| `0x0006` | high | Configure Page 1 through `0x1A07A`; a `0xFFFF` parameter instead calls `0x1A3A4` to disable Page 1. |
| `0x0007` | medium | Structured list parser at `0x15B6D`; reads tuples until `0xFFFF`, calls `0x2A4EF`, then finalizes through `0x2A575`. This is an object/resource-list loader, but the object type is not yet named. |
| `0x0008` | medium | Counted loop calling `0x15E7E` and `0x24334`; behaves as a per-frame/service delay with polling. Exact time unit is not yet proven. |
| `0x0009` | high | Read two words and replace the active script offset + segment: a far jump to another script stream. |
| `0x000A` | low-medium | Reads parameters, masks one with `0x7FFF`, and calls shared service `0x258EA`. Likely resource/object/effect creation, but this remains intentionally unnamed. |
| `0x000B` | high | Read duration, capture tick via `0x24364 -> 0x26E62`, then poll `0x24334` until elapsed ticks reach the requested value. |
| `0x000C` | low-medium | Calls per-frame service `0x15E7E` and manipulates `0x3D20`, `0x3D0B`, and `0x3D0C` I/O bits. Exact peripheral meaning is still open. |
| `0x000D` | low | Store the command parameter into interpreter-local state. Its later semantic role is still being traced. |
| `0x000E` | high | Call `0x1A6B0` to fill all 256 palette entries with one supplied word. |
| `0xFFFF` | high | End script. |

## Supporting engine functions

The VM led directly to a set of graphics/palette functions whose purposes can now be named with high confidence:

- `0x1A07A` — Page 1 layer setup/upload
- `0x1A266` — Page 2 layer setup
- `0x1A10F` — load a 256-entry palette
- `0x1A388` — set palette bit 15 on one entry
- `0x1A396` — write one palette entry
- `0x1A3A4` / `0x1A3B5` — disable Page 1 / Page 2
- `0x1A6B0` — fill all 256 palette entries with one color word
- `0x1A30B` — RGB555 component math used by palette transitions
- `0x1A60E` — read one word from a segmented/far pointer
- `0x26E62` — return the global tick word at `0x1F11`

## Startup compatibility path

The wrapper at `0x15980` is called once from the large startup routine containing word `0x2405D`.

- `0x157CC` follows a far pointer obtained from system-ROM segment `0x3F` and checks the bytes/words for `T`, `V`, space, `1`, `.`, `0` — the literal **`TV 1.0`** signature.
- A successful signature check selects the newer resource path beginning at `0x15BCB`.
- A non-matching/older structure can select `0x159B3`, subject to the startup state established by `0x156BC`.
- Both paths drive shared palette/page/object primitives and appear to implement firmware/VTech-intro compatibility.

## Why this still matters

This separates **platform startup graphics** from **Care Bears game content**, preventing false scene boundaries. The next reverse target is now the game-specific dispatch/state machinery after the `0x15980` startup call, while the graphics helpers discovered through this VM remain reusable for decoding game resources.

# Graphics reverse engineering

## SPG2xx rendering model

The SPG2xx renderer uses packed indexed pixels with **2, 4, 6, or 8 bits per pixel**. Background tiles and sprites can use widths/heights of **8, 16, 32, or 64 pixels** depending on attributes. Palette RAM is at word addresses `0x2B00–0x2BFF` and stores 16-bit RGB555-like entries used by the PPU.

MAME's SPG2xx implementation confirms the core V.Smile video map:

- `0x2800–0x28FF`: PPU/video registers
- `0x2900–0x29FF`: scroll RAM
- `0x2A00–0x2AFF`: horizontal-compression RAM
- `0x2B00–0x2BFF`: palette RAM
- `0x2C00–0x2FFF`: sprite RAM

The renderer consumes packed pixel bits MSB-first. `tools/render_tiles.py` implements a source-neutral raw tile-sheet view of these packed formats.

## Current cartridge findings

### HIGH

`0x000000–0x007FFF` is a compact graphics-like bank. Interpreting it as raw/indexed image data exposes coherent repeated shapes rather than code or audio structure. After `0x008000`, HIGH is zero until the audio/music region begins near `0x035E66`.

### LOW: main graphics bank

Two major non-code data/asset banks are evident:

- `0x090000–0x10FFFF`
- `0x200000–0x3FFFFF`

The start of the second bank is now substantially stronger than a generic entropy classification. LOW `0x200000–0x200013` is zero, and rendering from **LOW `0x200014`** as **4-bpp, MSB-first packed pixels with 8×8 tile granularity** immediately produces coherent sprite/tile silhouettes. Equivalent 8-bpp views are visibly inconsistent/striped. This makes `0x200014` a high-confidence start of a real 4-bpp graphics stream.

This does **not** imply that every byte through `0x3FFFFF` uses the same tile dimensions or mode; later portions visibly change structure and still need descriptor-driven boundaries.

## Code → PPU cross-references

`tools/unsp_hw_xrefs.py` performs a conservative direct-memory hardware-xref pass over the same recursive µ'nSP CFG used by the code analysis. The CFG now follows **29 validated bounded switch tables** instead of falling through their dispatches. On the verified US LOW dump it reaches **48,733 instruction starts** and recovers **679 direct hardware references**.

For graphics specifically:

- **56 direct PPU-register references**: 45 writes, 11 reads, across 12 first-reached function owners.
- **6 direct palette-RAM reads** from one routine.
- **6 direct sprite-RAM references**: 5 writes and 1 read.
- no direct references to `0x2900–0x2AFF`; those RAM windows are therefore likely reached indirectly in the recovered paths.

The hottest PPU clusters are:

| function word | LOW byte | PPU refs | significance |
|---:|---:|---:|---|
| `0x00C021` | `0x018042` | 12 | writes both page tile/attribute/segment state |
| `0x01A145` | `0x03428A` | 10 | page-control/attribute update cluster |
| `0x01A07A` | `0x0340F4` | 7 | page-1 control/scroll/attribute path |
| `0x01A266` | `0x0344CC` | 6 | page-2 scroll/control/attribute path |
| `0x00C809` | `0x019012` | 4 | page-1/page-2 X/Y scroll setup |
| `0x01A3C6` | `0x03478C` | 4 | PPU update helper |
| `0x0286D5` | `0x050DAA` | 4 | sprite/PPU status path |

These addresses line up with MAME's named SPG2xx registers, including:

- `0x2812/0x2818`: Page 1/2 attributes — depth, palette, dimensions, flips, and **BPP**
- `0x2813/0x2819`: Page 1/2 controls
- `0x2814/0x281A`: Page 1/2 tile addresses
- `0x2815/0x281B`: Page 1/2 attribute addresses
- `0x2820/0x2821`: Page 1/2 segment addresses
- `0x2822`: sprite segment address
- `0x2842`: sprite control
- `0x2862/0x2863`: video IRQ enable / status-acknowledge

That gives us concrete routines from which to propagate ROM graphics bases and BPP/palette settings instead of guessing them from image appearance.

### Palette and sprite anchors

Function **`0x028C63`** (LOW byte `0x0518C6`) directly reads palette RAM entries `0x2B31–0x2B36` in sequence. This is currently the cleanest palette-side code anchor.

Function **`0x024393`** (LOW byte `0x048726`) writes the final sprite-RAM words `0x2FFC–0x2FFF`, including a second write to `0x2FFC`. That is a concrete sprite-list/update anchor.

Exact machine-generated counts live in `analysis/hardware_xrefs_summary.json`. A second semantic pass is recorded in `analysis/video_routines.json`.

### Recovered page lifecycle

The PPU writers are now specific enough to separate responsibilities:

- `0x01A07A` initializes Page 1 with control `0x0002`, updates its scroll/attributes, and later sets control bit `0x0008` to enable it.
- `0x01A266` zeros Page 2 scroll, initializes control to `0x0006`, supplies its attributes, and later sets bit `0x0008` to enable it.
- `0x01A3A4` and `0x01A3B5` are small disable helpers that clear exactly bit 3 of Page 1 / Page 2 control.
- `0x01A3C6` preserves the rest of the attributes and replaces only bits `0x3000`, which MAME uses as the draw depth/priority field.
- `0x00C809` is a runtime two-page scroll updater.
- `0x0286D5` polls sprite-DMA status at `0x2872`, then writes zero to sprite control and both page controls in its shutdown/reset path.

Most importantly, `0x01A145` is a shared graphics setup path. It writes `0x003F` to **`0x3D2F`**, which MAME identifies as the µ'nSP **Data Segment (DS)** register; then it reads `DS:[0xFFC4]` and writes that same value to Page 1 Segment (`0x2820`), Page 2 Segment (`0x2821`), and Sprite Segment (`0x2822`). MAME's renderer multiplies each of those segment values by `0x40` to obtain the word-address graphics base. Resolving that one DS-backed value is therefore a direct route to the exact graphics-bank base used at runtime.

## Engine-side graphics anchors

The code path is now tied to the SPG2xx hardware directly:

- `0x1A145` initializes the graphics subsystem, clears scroll RAM, enables sprites, and sets Page 1/Page 2/Sprite segment addresses.
- `0x1A07A` configures Page 1 and uploads its layer data.
- `0x1A266` configures Page 2.
- `0x1A10F` loads a complete 256-entry palette.
- `0x159B3` is a 14-opcode scene/resource VM that invokes those functions from data-driven scripts.

See [`SCRIPT_VM.md`](SCRIPT_VM.md).


## Recovered palette upload pipeline

The palette path is now identified statically rather than inferred from palette-RAM contents.

### Full 256-color upload — `0x01A10F`

Function `0x01A10F` selects a far source descriptor from the table rooted by globals `0x0015/0x0016`, sets the destination to **palette RAM `0x2B00`**, sets the transfer count to **`0x0100` words**, and calls the shared far block-transfer routine at `0x00BF93`.

The key sequence is:

```text
index *= 2
DS = [0x0016]
descriptor = DS:[[0x0015] + index]
destination = 0x2B00
count = 0x0100
call 0x00BF93
```

This is a complete 256-entry palette upload.

### One 16-color bank — `0x01A127`

Function `0x01A127` performs the corresponding bank-sized update. It multiplies the selected bank by 16, applies that offset to both the far source and palette-RAM destination, sets the count to **`0x0010` words**, and calls the same transfer primitive.

Thus the game can replace one 16-color palette bank without rewriting all 256 entries:

```text
source += bank * 16
destination = 0x2B00 + bank * 16
count = 0x0010
call 0x00BF93
```

The palette descriptor root globals are initialized by `0x01A145` from the high-address interface block:

- `[0x0015] = DS=0x3F:[0xFFC2]`
- `[0x0016] = DS=0x3F:[0xFFC3]`

Resolving those two words in the active V.Smile bank state is now the direct route to the cartridge's runtime RGB555 palette tables.

### Transfer primitive

`0x00BF93` is a shared far/block-transfer routine. Its inner store path reaches `0x01FEF2`, whose terminal operation at `0x01FEF0` is an indirect 16-bit store. This confirms that the palette routines above are real memory transfers rather than register setup that merely resembles one.

### Scroll-RAM initialization — `0x01A107`

`0x01A107` is now fully identified as a word-fill primitive:

```text
while (r3 != 0) {
    *r2++ = r1;
    --r3;
}
```

`0x01A145` calls it with:

```text
r1 = 0
r2 = 0x2900
r3 = 0x0100
```

so the graphics setup path explicitly clears the entire **256-word scroll RAM window `0x2900–0x29FF`**.

Machine-readable evidence for these routines is in `analysis/palette_pipeline.json`.

## Why a raw tile sheet is not enough

A correct reconstruction still needs the runtime-selected combination of:

- graphics base/segment;
- tile or sprite index;
- width/height;
- 2/4/6/8-bpp mode;
- palette bank;
- flips/blending;
- background tilemap / extra-attribute map;
- runtime palette contents.

The static 4-bpp result at `0x200014` tells us a real format boundary. The PPU xrefs tell us where the game supplies the missing runtime parameters.

## Next graphics work

The hardware-side renderer is reconstructed through page/sprite scanline and
320×256 logical-frame composition. Fresh decode also proves each two-word
palette descriptor selected by `0x1A10F/0x1A127` is:

1. **source word offset**
2. **source segment**

The 16-color bank loader adds `16 × bank` to the source offset while keeping
the segment unchanged.

The remaining problem is now **live Care Bears scene binding**:

1. resolve the active V.Smile-bank values behind `DS=0x3F:[0xFFC2..0xFFC4]`;
2. bind game mode/resource setup to Page 1/Page 2 tilemaps, extended-attribute
   maps, sprite RAM, palette ID, and row-scroll state;
3. emit exact Care Bears scene manifests against the already reconstructed
   logical ROM addressing and renderer.

A ROM-wide direct-call census found the known direct Page/Palette setup calls
belong to the startup/system compatibility path (`0x156BC`, `0x15913`,
VM `0x159B3`, and newer path `0x15BCB`), not to recovered Care Bears class
methods or mode callbacks. Game-side scene binding therefore appears to be
indirect/data-driven rather than another direct call to those startup helpers.


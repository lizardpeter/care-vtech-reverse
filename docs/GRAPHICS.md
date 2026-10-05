# Graphics reverse engineering

## SPG2xx rendering model

The SPG2xx renderer uses packed indexed pixels with **2, 4, 6, or 8 bits per pixel**. Background tiles and sprites can use widths/heights of **8, 16, 32, or 64 pixels** depending on attributes. Palette RAM holds 16-bit RGB555 values; bit 15 participates in transparency handling.

The renderer consumes packed pixel bits MSB-first. `tools/render_tiles.py` implements a source-neutral raw tile-sheet view of these packed formats. It renders palette indices to grayscale by default, so it is useful before the correct runtime palette has been associated with an asset.

## Current cartridge findings

### HIGH

`0x000000–0x007FFF` is a compact graphics-like bank. Interpreting it as raw/indexed image data exposes coherent repeated shapes rather than code or audio structure. After `0x008000`, HIGH is zero until the audio/music region begins near `0x035E66`.

### LOW

Two major non-code data/asset banks are evident:

- `0x090000–0x10FFFF`
- `0x200000–0x3FFFFF`

The second occupies roughly the final half of LOW and is the strongest candidate for the game's main packed graphics payload. Exact per-object boundaries are still being derived from pointer tables and rendering call sites; large monotonic-looking numeric runs are **not** being labeled as pointer tables until target validation proves them.

## Why a raw tile sheet is not enough

A correct reconstruction needs several pieces that can be selected dynamically by code:

- graphics base/segment;
- tile or sprite index;
- width/height;
- 2/4/6/8-bpp mode;
- palette bank;
- flips/blending;
- background tilemap / extra-attribute map;
- runtime palette contents.

Therefore the graphics plan is to combine static bank discovery with code xrefs to PPU registers and, where useful, MAME debugger traces. This avoids “pretty but wrong” extraction where bit depth or tile dimensions are guessed from visual noise.

## Next graphics work

1. identify routines writing PPU graphics-base and tilemap registers;
2. propagate constant/far-pointer values feeding those writes;
3. recover tile/sprite tables and palette sources;
4. emit manifest entries tying source ROM ranges to format parameters;
5. export lossless PNGs/sheets only after parameters are proven;
6. correlate assets with the five Learning Adventure games and four Learning Zone games/screens.

#!/usr/bin/env python3
"""Render raw SPG2xx packed tile pixels to a grayscale PGM tile sheet.

This is palette-agnostic: pixel indices are scaled to 0..255.
SPG2xx indexed pixels are packed MSB-first at 2, 4, 6, or 8 bits/pixel.
"""
from __future__ import annotations
import argparse
from pathlib import Path

def read_indices(blob: bytes, bit_offset: int, count: int, bpp: int) -> list[int]:
    out=[]; mask=(1<<bpp)-1
    for _ in range(count):
        byte_i=bit_offset>>3; shift_in_byte=bit_offset&7
        need=bpp+shift_in_byte; nbytes=(need+7)//8
        chunk=int.from_bytes(blob[byte_i:byte_i+nbytes],"big")
        shift=nbytes*8-shift_in_byte-bpp
        out.append((chunk>>shift)&mask); bit_offset+=bpp
    return out

def main() -> None:
    ap=argparse.ArgumentParser()
    ap.add_argument("rom",type=Path); ap.add_argument("output",type=Path)
    ap.add_argument("--start",type=lambda x:int(x,0),default=0,help="raw byte offset")
    ap.add_argument("--bpp",type=int,choices=(2,4,6,8),required=True)
    ap.add_argument("--tile-width",type=int,choices=(8,16,32,64),default=8)
    ap.add_argument("--tile-height",type=int,choices=(8,16,32,64),default=8)
    ap.add_argument("--tiles",type=int,default=256); ap.add_argument("--columns",type=int,default=16)
    ap.add_argument("--gap",type=int,default=1)
    args=ap.parse_args(); blob=args.rom.read_bytes()
    px_per_tile=args.tile_width*args.tile_height
    bits_per_tile=px_per_tile*args.bpp
    if bits_per_tile%8: raise SystemExit("tile size is not byte-aligned")
    bytes_per_tile=bits_per_tile//8
    end=args.start+args.tiles*bytes_per_tile
    if args.start<0 or end>len(blob):
        raise SystemExit(f"requested tiles need bytes 0x{args.start:X}..0x{end:X}, file has 0x{len(blob):X}")
    rows=(args.tiles+args.columns-1)//args.columns
    width=args.columns*args.tile_width+(args.columns-1)*args.gap
    height=rows*args.tile_height+(rows-1)*args.gap
    image=bytearray(width*height); max_index=(1<<args.bpp)-1
    for tile in range(args.tiles):
        tx=tile%args.columns; ty=tile//args.columns
        base=args.start+tile*bytes_per_tile
        indices=read_indices(blob,base*8,px_per_tile,args.bpp)
        for y in range(args.tile_height):
            dst_y=ty*(args.tile_height+args.gap)+y
            for x in range(args.tile_width):
                dst_x=tx*(args.tile_width+args.gap)+x
                idx=indices[y*args.tile_width+x]
                image[dst_y*width+dst_x]=round(idx*255/max_index)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open("wb") as f:
        f.write(f"P5\n{width} {height}\n255\n".encode("ascii")); f.write(image)

if __name__=="__main__":
    main()

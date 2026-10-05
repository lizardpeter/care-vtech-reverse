#!/usr/bin/env python3
"""Render raw ROM bytes as an 8-bit grayscale PGM for fast graphics reconnaissance."""
from __future__ import annotations
import argparse
from pathlib import Path

def main() -> None:
    ap=argparse.ArgumentParser()
    ap.add_argument("rom",type=Path); ap.add_argument("output",type=Path)
    ap.add_argument("--offset",type=lambda x:int(x,0),default=0)
    ap.add_argument("--width",type=int,default=320); ap.add_argument("--height",type=int,default=240)
    args=ap.parse_args(); data=args.rom.read_bytes(); n=args.width*args.height
    payload=data[args.offset:args.offset+n]
    if len(payload)!=n:
        raise SystemExit(f"need {n} bytes at {args.offset:#x}; only {len(payload)} available")
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_bytes(f"P5\n{args.width} {args.height}\n255\n".encode("ascii")+payload)
    print(f"wrote {args.output} from {args.rom.name}+{args.offset:#x}")

if __name__=="__main__":
    main()

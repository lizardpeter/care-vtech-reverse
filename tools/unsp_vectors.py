#!/usr/bin/env python3
"""Report the µ'nSP FIQ/reset/IRQ vector table from a V.Smile LOW ROM."""
from __future__ import annotations
import argparse
from pathlib import Path
import struct

VECTORS = [
    ("FIQ", 0xFFF6), ("RESET", 0xFFF7),
    ("IRQ0", 0xFFF8), ("IRQ1", 0xFFF9), ("IRQ2", 0xFFFA), ("IRQ3", 0xFFFB),
    ("IRQ4", 0xFFFC), ("IRQ5", 0xFFFD), ("IRQ6", 0xFFFE), ("IRQ7", 0xFFFF),
]

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("low", type=Path)
    args = ap.parse_args()
    data = args.low.read_bytes()
    if len(data) < 0x20000:
        raise SystemExit("file is too small to contain the low-segment vector table")
    print("vector  slot_word  target_word  target_low_byte")
    for name, slot in VECTORS:
        target = struct.unpack_from("<H", data, slot * 2)[0]
        print(f"{name:5s}  0x{slot:04X}     0x{target:06X}    0x{target * 2:06X}")

if __name__ == "__main__":
    main()

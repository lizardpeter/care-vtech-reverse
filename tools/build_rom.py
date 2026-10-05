#!/usr/bin/env python3
"""Build the logical V.Smile cartridge image from the verified two-chip dump."""

from __future__ import annotations

import argparse
import hashlib
import zlib
from pathlib import Path

LOW_SIZE = 0x400000
HIGH_SIZE = 0x200000
REGION_SIZE = 0x800000

KNOWN = {
    "low": {
        "size": LOW_SIZE,
        "crc32": "f0f2bd0f",
        "sha1": "a27f105fe32c3bfeb0ac4d745faafe1a12859045",
    },
    "high": {
        "size": HIGH_SIZE,
        "crc32": "ffb5790d",
        "sha1": "f84a8af1859e8f749856c3293f5d2fb01a7c1449",
    },
}


def digest(data: bytes) -> tuple[str, str]:
    return f"{zlib.crc32(data) & 0xffffffff:08x}", hashlib.sha1(data).hexdigest()


def verify(label: str, data: bytes) -> None:
    expected = KNOWN[label]
    crc32, sha1 = digest(data)
    if len(data) != expected["size"]:
        raise SystemExit(
            f"{label.upper()} size mismatch: got 0x{len(data):x}, "
            f"expected 0x{expected['size']:x}"
        )
    if crc32 != expected["crc32"] or sha1 != expected["sha1"]:
        raise SystemExit(
            f"{label.upper()} checksum mismatch:\n"
            f"  CRC32 got {crc32}, expected {expected['crc32']}\n"
            f"  SHA1  got {sha1}, expected {expected['sha1']}"
        )


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("low", type=Path)
    ap.add_argument("high", type=Path)
    ap.add_argument("output", type=Path)
    ap.add_argument(
        "--no-pad",
        action="store_true",
        help="write only the populated 6 MiB instead of the logical 8 MiB region",
    )
    args = ap.parse_args()

    low = args.low.read_bytes()
    high = args.high.read_bytes()
    verify("low", low)
    verify("high", high)

    image = low + high
    if not args.no_pad:
        image += bytes(REGION_SIZE - len(image))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(image)

    print("Verified Care Bears 80-092180 USA two-chip dump")
    print(f"LOW : 0x000000..0x{LOW_SIZE - 1:06x}")
    print(f"HIGH: 0x{LOW_SIZE:06x}..0x{LOW_SIZE + HIGH_SIZE - 1:06x}")
    if not args.no_pad:
        print(f"OPEN: 0x{LOW_SIZE + HIGH_SIZE:06x}..0x{REGION_SIZE - 1:06x}")
    print(f"Wrote {len(image)} bytes to {args.output}")


if __name__ == "__main__":
    main()

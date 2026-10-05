#!/usr/bin/env python3
"""Generate a structural report for the Care Bears V.Smile ROM pair."""

from __future__ import annotations

import argparse
import collections
import hashlib
import json
import math
import zlib
from pathlib import Path

LOW_SIZE = 0x400000
HIGH_SIZE = 0x200000
REGION_SIZE = 0x800000

KNOWN = {
    "low": (
        LOW_SIZE,
        "f0f2bd0f",
        "a27f105fe32c3bfeb0ac4d745faafe1a12859045",
    ),
    "high": (
        HIGH_SIZE,
        "ffb5790d",
        "f84a8af1859e8f749856c3293f5d2fb01a7c1449",
    ),
}


def file_info(data: bytes) -> dict:
    return {
        "size": len(data),
        "size_hex": f"0x{len(data):x}",
        "crc32": f"{zlib.crc32(data) & 0xffffffff:08x}",
        "sha1": hashlib.sha1(data).hexdigest(),
        "md5": hashlib.md5(data).hexdigest(),
    }


def verify(label: str, data: bytes) -> None:
    size, crc32, sha1 = KNOWN[label]
    got = file_info(data)
    if (got["size"], got["crc32"], got["sha1"]) != (size, crc32, sha1):
        raise SystemExit(f"{label.upper()} is not the verified retail dump: {got}")


def entropy(data: bytes) -> float:
    if not data:
        return 0.0
    counts = collections.Counter(data)
    n = len(data)
    return -sum((v / n) * math.log2(v / n) for v in counts.values())


def zero_runs(data: bytes, minimum: int = 0x1000) -> list[dict]:
    out = []
    i = 0
    while i < len(data):
        if data[i] != 0:
            i += 1
            continue
        j = i + 1
        while j < len(data) and data[j] == 0:
            j += 1
        if j - i >= minimum:
            out.append(
                {
                    "start": i,
                    "start_hex": f"0x{i:x}",
                    "end_exclusive": j,
                    "end_exclusive_hex": f"0x{j:x}",
                    "length": j - i,
                    "length_hex": f"0x{j - i:x}",
                }
            )
        i = j
    return out


def profile(data: bytes, chunk: int = 0x10000) -> list[dict]:
    result = []
    for offset in range(0, len(data), chunk):
        block = data[offset : offset + chunk]
        result.append(
            {
                "start": offset,
                "start_hex": f"0x{offset:x}",
                "entropy": round(entropy(block), 4),
                "nonzero_fraction": round(
                    sum(value != 0 for value in block) / len(block), 6
                ),
            }
        )
    return result


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("low", type=Path)
    ap.add_argument("high", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    low = args.low.read_bytes()
    high = args.high.read_bytes()
    verify("low", low)
    verify("high", high)

    populated = low + high
    report = {
        "title": "Care Bears - A Lesson in Caring 92180 (US) [TWO CHIP]",
        "low": file_info(low),
        "high": file_info(high),
        "logical_image": {
            "populated_bytes": len(populated),
            "software_list_region_bytes": REGION_SIZE,
            "low_offset": 0,
            "high_offset": LOW_SIZE,
            "unpopulated_tail_start": LOW_SIZE + HIGH_SIZE,
        },
        "observed": {
            "first_nonzero": next(i for i, b in enumerate(populated) if b),
            "last_nonzero": max(i for i, b in enumerate(populated) if b),
            "large_zero_runs": zero_runs(populated),
            # These are current reverse-engineering landmarks, not a claim that
            # the cartridge has a standardized header at these exact offsets.
            "candidate_bootstrap_byte_offset": 0x10012,
            "candidate_bootstrap_word_address": 0x8009,
            "candidate_secondary_entry_byte_offset": 0x100AC,
            "candidate_secondary_entry_word_address": 0x8056,
        },
        "profile_64k": profile(populated),
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Index and optionally carve known V.Smile SunPlus audio objects.

No ROM data is bundled with this project. The parser recognizes the two header
families currently observed in the Care Bears HIGH chip and records metadata.
"""
from __future__ import annotations
import argparse
import json
import struct
from collections import Counter
from pathlib import Path

FORMATS = {
    b"Sunplus Tech.02.": {"kind": "instrument", "extension": ".st2i", "codec_hint": "PCM/ADPCM family"},
    b"SunplusTech.02.": {"kind": "voice_sfx", "extension": ".st2v", "codec_hint": "IMA-ADPCM-like"},
}
HEADER_SIZE = 0x28

def occurrences(data: bytes, sig: bytes):
    pos = 0
    while True:
        pos = data.find(sig, pos)
        if pos < 0:
            return
        yield pos
        pos += 1

def index(data: bytes) -> list[dict]:
    rows = []
    for sig, info in FORMATS.items():
        for off in occurrences(data, sig):
            if off + HEADER_SIZE > len(data):
                continue
            rate, declared_size, u1, u2, u3, u4 = struct.unpack_from("<6I", data, off + 0x10)
            nominal_end = min(len(data), off + HEADER_SIZE + max(0, declared_size - 2))
            rows.append({
                "offset": off, "kind": info["kind"], "signature": sig.decode("ascii"),
                "sample_rate": rate, "declared_size": declared_size,
                "fields": [u1, u2, u3, u4], "nominal_end": nominal_end,
                "codec_hint": info["codec_hint"], "extension": info["extension"],
            })
    rows.sort(key=lambda r: r["offset"])
    return rows

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="HIGH chip or logical image containing the audio objects")
    ap.add_argument("--json", type=Path, help="write metadata index")
    ap.add_argument("--out", type=Path, help="carve nominal object blobs; never commit these")
    args = ap.parse_args()
    data = args.rom.read_bytes()
    rows = index(data)
    if args.out:
        args.out.mkdir(parents=True, exist_ok=True)
        counters = Counter()
        for row in rows:
            i = counters[row["kind"]]
            counters[row["kind"]] += 1
            name = f"{row['kind']}_{i:03d}_{row['offset']:06x}{row['extension']}"
            args.out.joinpath(name).write_bytes(data[row["offset"]:row["nominal_end"]])
    report = {
        "count": len(rows),
        "counts": dict(Counter(r["kind"] for r in rows)),
        "sample_rates": {
            kind: dict(sorted(Counter(r["sample_rate"] for r in rows if r["kind"] == kind).items()))
            for kind in sorted(set(r["kind"] for r in rows))
        },
        "objects": rows,
    }
    text = json.dumps(report, indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(text + "\n", encoding="utf-8")
    print(json.dumps({k: v for k, v in report.items() if k != "objects"}, indent=2))

if __name__ == "__main__":
    main()

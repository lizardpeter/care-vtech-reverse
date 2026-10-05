#!/usr/bin/env python3
"""Index and optionally carve known V.Smile SunPlus audio objects.

No ROM data is bundled with this project. The parser recognizes the two header
families observed in the Care Bears HIGH chip and records metadata.
"""
from __future__ import annotations
import argparse
import json
import struct
from collections import Counter
from pathlib import Path

FORMATS = {
    b"Sunplus Tech.02.": {"kind": "instrument", "extension": ".st2i", "codec_hint": "PCM/sample family"},
    b"SunplusTech.02.": {"kind": "voice_sfx", "extension": ".st2v", "codec_hint": "standard mono IMA ADPCM, low nibble first"},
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

            # Voice/SFX objects have a now-proven physical-size invariant:
            # total object bytes == u1 * 2 == u2 * 2.  This holds for all
            # 298 objects and lands the final object exactly at HIGH EOF.
            physical_end = None
            boundary_proven = False
            if info["kind"] == "voice_sfx" and u1 == u2:
                candidate = off + u1 * 2
                if off + HEADER_SIZE <= candidate <= len(data):
                    physical_end = candidate
                    boundary_proven = True

            # Instrument boundaries are not all back-to-back, so keep the
            # historical nominal carve until their header size fields are
            # completely understood.
            nominal_end = min(len(data), off + HEADER_SIZE + max(0, declared_size - 2))
            carve_end = physical_end if physical_end is not None else nominal_end

            rows.append({
                "offset": off,
                "kind": info["kind"],
                "signature": sig.decode("ascii"),
                "sample_rate": rate,
                "declared_size": declared_size,
                "fields": [u1, u2, u3, u4],
                "nominal_end": nominal_end,
                "physical_end": physical_end,
                "boundary_proven": boundary_proven,
                "stored_payload_bytes": (physical_end - off - HEADER_SIZE) if physical_end is not None else None,
                "carve_end": carve_end,
                "codec_hint": info["codec_hint"],
                "extension": info["extension"],
            })

    rows.sort(key=lambda r: r["offset"])

    # Cross-check every voice boundary against the next voice header, with the
    # final object required to land exactly at EOF.
    voices = [r for r in rows if r["kind"] == "voice_sfx"]
    for i, row in enumerate(voices):
        expected = voices[i + 1]["offset"] if i + 1 < len(voices) else len(data)
        row["boundary_matches_next_voice_or_eof"] = row["physical_end"] == expected

    return rows

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="HIGH chip or logical image containing the audio objects")
    ap.add_argument("--json", type=Path, help="write metadata index")
    ap.add_argument("--out", type=Path, help="carve object blobs; never commit these")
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
            args.out.joinpath(name).write_bytes(data[row["offset"]:row["carve_end"]])

    voice_rows = [r for r in rows if r["kind"] == "voice_sfx"]
    report = {
        "count": len(rows),
        "counts": dict(Counter(r["kind"] for r in rows)),
        "sample_rates": {
            kind: dict(sorted(Counter(r["sample_rate"] for r in rows if r["kind"] == kind).items()))
            for kind in sorted(set(r["kind"] for r in rows))
        },
        "voice_boundary_invariant": {
            "all_u1_equal_u2": all(r["fields"][0] == r["fields"][1] for r in voice_rows),
            "all_boundaries_match_next_voice_or_eof": all(r["boundary_matches_next_voice_or_eof"] for r in voice_rows),
            "count": len(voice_rows),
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

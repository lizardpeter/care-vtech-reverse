#!/usr/bin/env python3
"""Decode both serialized object sections inside each per-mode resource block.

Every mode's resource block starts at 0xADA7[public_mode_id].  At resource
offset 0x12C there are two related object-list encodings:

* optional 0x4443-tagged section (17 / 39 modes)
* mandatory 0x4643-tagged section (39 / 39 modes)

The two formats are intentionally preserved separately instead of flattening
them, because the loader has separate construction loops for them.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from class_descriptors import scan_descriptors, words_from

MODE_COUNT = 39
RESOURCE_TABLE = 0xADA7
OBJECT_SECTION_OFFSET = 0x12C
MARKER_4443 = 0x4443
MARKER_4643 = 0x4643
RECORD_WORDS = 7

def far(seg: int, off: int) -> int:
    return (seg << 16) | off

def pointers(words: list[int]) -> list[int]:
    return [
        far(words[RESOURCE_TABLE + i * 2], words[RESOURCE_TABLE + i * 2 + 1])
        for i in range(MODE_COUNT)
    ]

def regular_record(words: list[int], p: int, marker: int, descriptors: set[int]) -> dict:
    raw = words[p:p + RECORD_WORDS]
    if len(raw) != RECORD_WORDS:
        raise ValueError(f"truncated record at 0x{p:x}")
    if raw[5] not in descriptors or raw[6] != marker:
        raise ValueError(
            f"invalid 0x{marker:04x} record at 0x{p:x}: "
            f"descriptor=0x{raw[5]:04x}, marker=0x{raw[6]:04x}"
        )
    return {
        "record_word": p,
        "record_byte": p * 2,
        "field0": raw[0],
        "field1": raw[1],
        "field2": raw[2],
        "field3": raw[3],
        "field4": raw[4],
        "descriptor_word": raw[5],
        "marker": raw[6],
    }

def parse_mode(words: list[int], mode_id: int, start: int, descriptors: set[int]) -> dict:
    p = start + OBJECT_SECTION_OFFSET

    section_4443 = None
    if p + 4 < len(words) and words[p + 4] == MARKER_4443:
        count = words[p + 2]
        head_descriptor = words[p + 3]
        if head_descriptor not in descriptors:
            raise ValueError(f"invalid 0x4443 compact head descriptor at mode 0x{mode_id:02x}")

        records = []
        q = p + 5
        for _ in range(max(0, count - 1)):
            records.append(regular_record(words, q, MARKER_4443, descriptors))
            q += RECORD_WORDS

        trailer = words[q:q + 2]
        if len(trailer) != 2:
            raise ValueError("truncated 0x4443 trailer")
        q += 2

        section_4443 = {
            "start_word": p,
            "start_byte": p * 2,
            "count": count,
            "compact_head": {
                "field0": words[p],
                "field1": words[p + 1],
                "count": count,
                "descriptor_word": head_descriptor,
                "marker": MARKER_4443,
            },
            "regular_record_count": len(records),
            "regular_records": records,
            "trailer_words": trailer,
        }
        p = q

    # All 39 blocks have the second section.  Its first seven-word record is
    # also the section header: field3 equals the exact record count.
    first = regular_record(words, p, MARKER_4643, descriptors)
    count = first["field3"]
    records_4643 = [first]
    q = p + RECORD_WORDS
    for _ in range(max(0, count - 1)):
        records_4643.append(regular_record(words, q, MARKER_4643, descriptors))
        q += RECORD_WORDS

    terminator = words[q:q + RECORD_WORDS]
    if len(terminator) != RECORD_WORDS:
        raise ValueError("truncated 0x4643 terminator")
    if terminator[5] != 0 or terminator[6] != 0:
        raise ValueError(
            f"mode 0x{mode_id:02x} 0x4643 section lacks zero-class terminator"
        )

    return {
        "mode_id": mode_id,
        "resource_block_word": start,
        "resource_block_byte": start * 2,
        "section_4443": section_4443,
        "section_4643": {
            "start_word": p,
            "start_byte": p * 2,
            "count": count,
            "records": records_4643,
            "terminator": {
                "record_word": q,
                "record_byte": q * 2,
                "raw_words": terminator,
            },
        },
    }

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW ROM or logical cartridge image")
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, 0x8000, 0x2BC00
    )
    descriptor_ids = {d["descriptor_word"] for d in descs}
    ptrs = pointers(words)

    modes = [
        parse_mode(words, mode_id, ptrs[mode_id], descriptor_ids)
        for mode_id in range(MODE_COUNT)
    ]

    count_4443 = sum(
        m["section_4443"]["count"]
        for m in modes
        if m["section_4443"] is not None
    )
    count_4643 = sum(m["section_4643"]["count"] for m in modes)

    usage_4443 = Counter()
    usage_4643 = Counter()
    for m in modes:
        s = m["section_4443"]
        if s is not None:
            usage_4443[s["compact_head"]["descriptor_word"]] += 1
            for r in s["regular_records"]:
                usage_4443[r["descriptor_word"]] += 1
        for r in m["section_4643"]["records"]:
            usage_4643[r["descriptor_word"]] += 1

    report = {
        "method": "per-mode resource block + fixed offset 0x12C + validated class/marker structure",
        "mode_count": MODE_COUNT,
        "modes_with_4443_section": sum(m["section_4443"] is not None for m in modes),
        "objects_4443": count_4443,
        "modes_with_4643_section": len(modes),
        "objects_4643": count_4643,
        "total_serialized_objects": count_4443 + count_4643,
        "descriptor_usage_4443": [
            {"descriptor_word": d, "objects": n}
            for d, n in usage_4443.most_common()
        ],
        "descriptor_usage_4643": [
            {"descriptor_word": d, "objects": n}
            for d, n in usage_4643.most_common()
        ],
        "modes": modes,
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

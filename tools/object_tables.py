#!/usr/bin/env python3
"""Recover fixed-size scene/object factory records in the Care Bears data bank.

A validated record is seven words:
    field0, field1, field2, field3, field4, class_descriptor, 0x4643

Consecutive records are grouped by exact seven-word stride.  Field semantics are
left raw until the owning loader is fully named.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from class_descriptors import scan_descriptors, words_from

MARKER = 0x4643
RECORD_WORDS = 7

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW ROM or logical cartridge image")
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, 0x8000, 0x2BC00
    )
    descriptor_ids = {d["descriptor_word"] for d in descriptors}

    records = []
    for p in range(0, len(words) - RECORD_WORDS + 1):
        descriptor = words[p + 5]
        if descriptor not in descriptor_ids or words[p + 6] != MARKER:
            continue
        records.append({
            "record_word": p,
            "record_byte": p * 2,
            "fields": words[p:p + 5],
            "descriptor_word": descriptor,
            "marker": MARKER,
        })

    groups = []
    current = []
    previous = None
    for row in records:
        if previous is None or row["record_word"] == previous + RECORD_WORDS:
            current.append(row)
        else:
            groups.append(current)
            current = [row]
        previous = row["record_word"]
    if current:
        groups.append(current)

    counts = Counter(r["descriptor_word"] for r in records)
    report = {
        "method": "validated class descriptor + trailing 0x4643 marker",
        "record_words": RECORD_WORDS,
        "marker": MARKER,
        "record_count": len(records),
        "group_count": len(groups),
        "distinct_descriptors": len(counts),
        "descriptor_usage": [
            {"descriptor_word": d, "records": n}
            for d, n in counts.most_common()
        ],
        "groups": [
            {
                "group_index": i,
                "start_word": group[0]["record_word"],
                "start_byte": group[0]["record_byte"],
                "record_count": len(group),
                "descriptors": [r["descriptor_word"] for r in group],
                "records": group,
            }
            for i, group in enumerate(groups)
        ],
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

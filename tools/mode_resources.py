#!/usr/bin/env python3
"""Join runtime modes to their per-mode resource blocks and serialized objects.

The game contains two distinct 39-entry tables:

1. mode registry at word 0x2C9B4 (10 words/record), whose records are stored
   in a non-numeric order but expose a public mode ID in field 0;
2. resource-block far-pointer table at word 0xADA7 (2 words/entry), indexed
   directly by *public mode ID*.

The mode loader proves the join: after copying the selected mode record into
locals, it pushes record field 0 to 0xC021.  0xC021 stores that value in
global 0x2052, doubles it, and indexes 0xADA7.

Within every one of the 39 resource blocks is exactly one consecutive group of
7-word serialized object records ending in marker 0x4643.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from class_descriptors import scan_descriptors, words_from
from mode_registry import MODE_COUNT, MODE_RECORD_WORDS, MODE_TABLE

RESOURCE_TABLE = 0xADA7
RESOURCE_POINTER_WORDS = 2
OBJECT_RECORD_WORDS = 7
OBJECT_MARKER = 0x4643

def far(seg: int, off: int) -> int:
    return (seg << 16) | off

def resource_pointers(words: list[int]) -> list[int]:
    return [
        far(
            words[RESOURCE_TABLE + i * 2],
            words[RESOURCE_TABLE + i * 2 + 1],
        )
        for i in range(MODE_COUNT)
    ]

def serialized_groups(words: list[int], descriptors: set[int]) -> list[list[dict]]:
    records = []
    for p in range(0, len(words) - OBJECT_RECORD_WORDS + 1):
        if words[p + 5] not in descriptors or words[p + 6] != OBJECT_MARKER:
            continue
        records.append({
            "record_word": p,
            "record_byte": p * 2,
            "fields": words[p:p + 5],
            "descriptor_word": words[p + 5],
            "marker": words[p + 6],
        })

    groups: list[list[dict]] = []
    current: list[dict] = []
    previous = None
    for row in records:
        if previous is None or row["record_word"] == previous + OBJECT_RECORD_WORDS:
            current.append(row)
        else:
            groups.append(current)
            current = [row]
        previous = row["record_word"]
    if current:
        groups.append(current)
    return groups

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

    # Registry is not stored in public-mode order.  Build mode -> registry row.
    registry = {}
    for index in range(MODE_COUNT):
        p = MODE_TABLE + index * MODE_RECORD_WORDS
        rec = words[p:p + MODE_RECORD_WORDS]
        registry[rec[0]] = {
            "registry_index": index,
            "record_word": p,
            "record_byte": p * 2,
            "raw_words": rec,
        }

    ptrs = resource_pointers(words)
    groups = serialized_groups(words, descriptor_ids)
    if len(groups) != MODE_COUNT:
        raise SystemExit(f"expected {MODE_COUNT} object groups, got {len(groups)}")

    modes = []
    validation_errors = []
    for mode_id in range(MODE_COUNT):
        start = ptrs[mode_id]
        end = ptrs[mode_id + 1] if mode_id + 1 < MODE_COUNT else len(words)
        in_block = [g for g in groups if start <= g[0]["record_word"] < end]

        if len(in_block) != 1:
            validation_errors.append({
                "mode_id": mode_id,
                "error": "expected exactly one object group in resource block",
                "matching_groups": len(in_block),
            })
            group = in_block[0] if in_block else []
        else:
            group = in_block[0]

        embedded_count = group[0]["fields"][3] if group else None
        if group and embedded_count != len(group):
            validation_errors.append({
                "mode_id": mode_id,
                "error": "embedded object count mismatch",
                "embedded_count": embedded_count,
                "actual_count": len(group),
            })

        classes = Counter(row["descriptor_word"] for row in group)
        reg = registry.get(mode_id)
        if reg is None:
            validation_errors.append({
                "mode_id": mode_id,
                "error": "public mode missing from runtime registry",
            })

        modes.append({
            "mode_id": mode_id,
            "registry_index": reg["registry_index"] if reg else None,
            "registry_record_word": reg["record_word"] if reg else None,
            "resource_block_word": start,
            "resource_block_byte": start * 2,
            "resource_block_end_word_exclusive": end,
            "resource_block_end_byte_exclusive": end * 2,
            "resource_block_words": end - start,
            "object_group_word": group[0]["record_word"] if group else None,
            "object_group_byte": group[0]["record_byte"] if group else None,
            "object_count": len(group),
            "embedded_object_count": embedded_count,
            "class_counts": [
                {"descriptor_word": d, "records": n}
                for d, n in classes.most_common()
            ],
            "objects": group,
        })

    report = {
        "method": "public mode ID -> 0xADA7 resource pointer -> contained 0x4643 object group",
        "proof": {
            "mode_loader_word": 0x24EBD,
            "resource_loader_call_word": 0x24F5D,
            "resource_loader_word": 0xC021,
            "resource_index_global": 0x2052,
            "resource_pointer_table_word": RESOURCE_TABLE,
            "explanation": (
                "0x24F5B loads copied mode-record field 0 (public mode ID), "
                "pushes it, and calls 0xC021. 0xC021 stores the argument in "
                "0x2052 and indexes 0xADA7 at 2 words per mode."
            ),
        },
        "mode_count": MODE_COUNT,
        "resource_pointer_count": len(ptrs),
        "serialized_object_group_count": len(groups),
        "all_modes_have_one_group": not validation_errors,
        "validation_errors": validation_errors,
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

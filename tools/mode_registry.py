#!/usr/bin/env python3
"""Recover the 39-entry Care Bears runtime mode registry and spawn lists.

The root runtime controller indexes a 10-word table at µ'nSP word 0x2C9B4.
Each entry contains a public mode ID and a far pointer to a zero-terminated
list of 3-word object-construction records:

    descriptor, arg0, arg1

The central object creator is 0x212CC.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from class_descriptors import scan_descriptors, words_from

MODE_TABLE = 0x2C9B4
MODE_COUNT = 39
MODE_RECORD_WORDS = 10

def far(seg: int, off: int) -> int:
    return (seg << 16) | off

def parse_spawn_list(
    words: list[int], start: int, descriptors: set[int], max_records: int = 128
) -> tuple[list[dict], str | None]:
    if start == 0:
        return [], None
    rows = []
    p = start
    for _ in range(max_records):
        if p + 2 >= len(words):
            return rows, "outside_rom"
        descriptor = words[p]
        if descriptor == 0:
            return rows, None
        if descriptor not in descriptors:
            return rows, f"unknown_descriptor_0x{descriptor:04x}"
        arg0, arg1 = words[p + 1], words[p + 2]
        candidate = far(arg0, arg1) if arg0 <= 0x3f else None
        rows.append({
            "record_word": p,
            "record_byte": p * 2,
            "descriptor_word": descriptor,
            "arg0": arg0,
            "arg1": arg1,
            "arg_far_pointer_candidate": (
                candidate if candidate is not None and candidate < len(words) else None
            ),
        })
        p += 3
    return rows, "record_limit"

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

    modes = []
    spawn_counts = Counter()
    for index in range(MODE_COUNT):
        p = MODE_TABLE + index * MODE_RECORD_WORDS
        rec = words[p:p + MODE_RECORD_WORDS]
        if len(rec) != MODE_RECORD_WORDS:
            raise SystemExit("mode table runs outside ROM")

        primary = far(rec[1], rec[2])
        secondary = far(rec[3], rec[4]) if rec[3] or rec[4] else None
        spawns, spawn_error = parse_spawn_list(words, primary, descriptor_ids)
        for row in spawns:
            spawn_counts[row["descriptor_word"]] += 1

        modes.append({
            "table_index": index,
            "record_word": p,
            "record_byte": p * 2,
            "mode_id": rec[0],
            "primary_spawn_list_word": primary,
            "secondary_far_pointer": secondary,
            "flags": rec[5],
            "field6": rec[6],
            "field7": rec[7],
            "field8": rec[8],
            "field9": rec[9],
            "spawn_parse_error": spawn_error,
            "spawns": spawns,
        })

    ids = [m["mode_id"] for m in modes]
    report = {
        "method": "fixed 39 x 10-word mode registry plus validated class spawn lists",
        "mode_table_word": MODE_TABLE,
        "mode_table_byte": MODE_TABLE * 2,
        "mode_record_words": MODE_RECORD_WORDS,
        "mode_count": len(modes),
        "mode_ids_are_exact_0_through_38": sorted(ids) == list(range(MODE_COUNT)),
        "distinct_spawned_descriptors": len(spawn_counts),
        "spawn_descriptor_mode_counts": [
            {"descriptor_word": d, "mode_records": n}
            for d, n in spawn_counts.most_common()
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

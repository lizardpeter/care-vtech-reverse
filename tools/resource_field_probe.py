#!/usr/bin/env python3
"""Cross-class evidence probe for serialized resource fields +3 and +4.

Fields +0/+1/+2 are proven as resource/type ID and X/Y placement. Field +3 is
known to feed a shared state/config service for B3A8, while field +4 remains
unnamed. This tool deliberately avoids universal naming from one class.

For every descriptor used by ordinary 0x4443/0x4643 records it reports:
- all field3/field4 values, frequencies, and mode coverage;
- correlations against resource IDs and coordinates;
- constructor CFG, calls, globals, immediate constants;
- whether the constructor reaches services already implicated by object state
  (0xEF45) or the 0x2034 resource/audio/visual family.

The report is designed for comparing multiple classes before promoting a
universal envelope-field name.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from activity_state_map import (
    all_method_starts,
    descriptor_map,
    method_report,
)
from class_descriptors import words_from
from object_tables import parse_mode, pointers

MODE_COUNT = 39
RELATED_SERVICES = {
    0x0EEBE: "resource_visual_service_eebe",
    0x0EF45: "object_state_service_ef45",
    0x0DFF9: "resource_service_dff9",
    0x0F23F: "resource_audio_service_f23f",
    0x0F525: "forced_audio_slot_release",
}


def ordinary_records(mode: dict) -> list[dict]:
    rows = []
    s4443 = mode["section_4443"]
    if s4443 is not None:
        rows.extend(
            {"section": "0x4443", **record}
            for record in s4443["regular_records"]
        )
    rows.extend(
        {"section": "0x4643", **record}
        for record in mode["section_4643"]["records"]
    )
    return rows


def counter_rows(counter: Counter) -> list[dict]:
    return [
        {"value": value, "count": count}
        for value, count in counter.most_common()
    ]


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    descriptor_ids = set(descs)
    method_starts = all_method_starts(descs)
    ptrs = pointers(words)

    by_descriptor: dict[int, list[dict]] = defaultdict(list)
    modes = []
    for mode_id in range(MODE_COUNT):
        parsed = parse_mode(words, mode_id, ptrs[mode_id], descriptor_ids)
        records = ordinary_records(parsed)
        for record in records:
            row = {"mode_id": mode_id, **record}
            by_descriptor[record["descriptor_word"]].append(row)
        modes.append({
            "mode_id": mode_id,
            "ordinary_record_count": len(records),
        })

    descriptor_rows = []
    for descriptor_word, records in sorted(by_descriptor.items()):
        descriptor = descs[descriptor_word]
        ctor = method_report(
            words,
            descriptor["constructor_target_word"],
            method_starts,
            descriptor_ids,
        )

        calls = {
            row["target_word"]: row["refs"]
            for row in ctor["top_calls"]
        }
        related = [
            {
                "service_word": service,
                "provisional_role": role,
                "refs": calls[service],
            }
            for service, role in RELATED_SERVICES.items()
            if service in calls
        ]

        field3 = Counter(record["field3"] for record in records)
        field4 = Counter(record["field4"] for record in records)
        resource_ids = Counter(record["field0"] for record in records)
        xs = Counter(record["field1"] for record in records)
        ys = Counter(record["field2"] for record in records)
        mode_counts = Counter(record["mode_id"] for record in records)

        pair_03 = Counter(
            (record["field0"], record["field3"])
            for record in records
        )
        pair_34 = Counter(
            (record["field3"], record["field4"])
            for record in records
        )

        descriptor_rows.append({
            "descriptor_word": descriptor_word,
            "instance_words": descriptor["instance_words"],
            "record_count": len(records),
            "modes": counter_rows(mode_counts),
            "resource_type_ids": counter_rows(resource_ids),
            "x_values": counter_rows(xs),
            "y_values": counter_rows(ys),
            "field3_values": counter_rows(field3),
            "field4_values": counter_rows(field4),
            "field3_distinct": len(field3),
            "field4_distinct": len(field4),
            "field4_zero_fraction": (
                field4.get(0, 0) / len(records)
                if records else 0.0
            ),
            "resource_id_field3_pairs": [
                {"resource_type_id": pair[0], "field3": pair[1], "count": n}
                for pair, n in pair_03.most_common()
            ],
            "field3_field4_pairs": [
                {"field3": pair[0], "field4": pair[1], "count": n}
                for pair, n in pair_34.most_common()
            ],
            "constructor": {
                "target_word": descriptor["constructor_target_word"],
                "instruction_starts": ctor["instruction_starts"],
                "top_calls": ctor["top_calls"],
                "global_refs": ctor["global_refs"],
                "created_descriptors": ctor["created_descriptors"],
                "sent_events": ctor["sent_events"],
                "related_services": related,
            },
        })

    descriptor_rows.sort(
        key=lambda row: (
            -row["record_count"],
            -row["field3_distinct"],
            -row["field4_distinct"],
            row["descriptor_word"],
        )
    )

    report = {
        "method": (
            "all ordinary serialized resource records across 39 public modes "
            "+ descriptor constructor CFG/call evidence"
        ),
        "mode_count": MODE_COUNT,
        "ordinary_record_count": sum(m["ordinary_record_count"] for m in modes),
        "descriptor_count": len(descriptor_rows),
        "known_semantics": {
            "field0": "resource/object type ID",
            "field1": "X placement coordinate",
            "field2": "Y placement coordinate",
            "field3": "per-object state/config value for B3A8; universal name unresolved",
            "field4": "unresolved",
        },
        "modes": modes,
        "descriptors": descriptor_rows,
        "proof_rule": (
            "Assign a universal field3/field4 semantic only after multiple "
            "unrelated constructors exhibit the same offset-specific behavior; "
            "do not infer it solely from value distributions."
        ),
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")


if __name__ == "__main__":
    main()

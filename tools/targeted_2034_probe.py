#!/usr/bin/env python3
"""Focused evidence probe for unresolved targeted event 0x2034.

The generic BB92 receiver proves that 0x2034 is globally broadcast but
selectively handled after a payload target/key is compared with receiver-owned
state. The exact payload ABI and the receiver key's source field are still
unresolved.

This probe joins three evidence domains for every 0x2034 receiver class:

- exact class descriptor + 0x2034 handler address;
- handler CFG/calls/globals/immediates and raw control-flow instructions;
- every ordinary serialized 0x4443/0x4643 resource record for that class,
  including resource ID, X/Y, field3, and field4 values.

The output is intended to prove the target-key source without guessing from
value distributions alone.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from activity_state_map import (
    all_method_starts,
    descriptor_map,
    direct_mem,
    method_report,
    walk_method,
)
from class_descriptors import immediate16_load, words_from
from object_tables import parse_mode, pointers
from unsp_cfg import decode_control

EVENT_2034 = 0x2034
MODE_COUNT = 39

RELATED_SERVICES = {
    0x0EEBE: "resource_visual_service_eebe",
    0x0EF45: "object_state_service_ef45",
    0x0DFF9: "resource_service_dff9",
    0x0F23F: "resource_audio_service_f23f",
    0x0F525: "forced_audio_slot_release",
}


def handler_for_event(desc: dict, event_id: int) -> dict | None:
    for handler in desc["handlers"]:
        if not handler.get("null") and handler["event_id"] == event_id:
            return handler
    return None


def ordinary_records(mode: dict) -> list[dict]:
    rows = []
    section = mode["section_4443"]
    if section is not None:
        rows.extend(
            {"section": "0x4443", **record}
            for record in section["regular_records"]
        )
    rows.extend(
        {"section": "0x4643", **record}
        for record in mode["section_4643"]["records"]
    )
    return rows


def compact_records(mode: dict) -> list[dict]:
    section = mode["section_4443"]
    if section is None:
        return []
    head = section["compact_head"]
    return [{
        "section": "0x4443_compact_head",
        "record_word": section["start_word"],
        "field0": head["field0"],
        "field1": head["field1"],
        "field2": None,
        "field3": None,
        "field4": None,
        "descriptor_word": head["descriptor_word"],
        "marker": head["marker"],
    }]


def counter_rows(values) -> list[dict]:
    counter = Counter(values)
    return [
        {"value": value, "count": count}
        for value, count in counter.most_common()
    ]


def raw_handler_evidence(
    words: list[int],
    handler_word: int,
    method_starts: set[int],
) -> dict:
    pcs = walk_method(words, handler_word, method_starts)
    instructions = []
    memory_sites = []
    immediates = Counter()

    for pc in sorted(pcs):
        ins = decode_control(words, pc)
        instructions.append({
            "pc_word": pc,
            "raw_words": words[pc:pc + ins.words],
            "kind": ins.kind,
            "target_word": ins.target,
            "valid": ins.valid,
        })

        mem = direct_mem(words, pc)
        if mem is not None:
            memory_sites.append({
                "pc_word": pc,
                **mem,
            })

        imm = immediate16_load(words, pc)
        if imm is not None:
            immediates[imm] += 1

    return {
        "instruction_starts": len(pcs),
        "instructions": instructions,
        "memory_sites": memory_sites,
        "immediate16_values": [
            {"value": value, "refs": refs}
            for value, refs in immediates.most_common()
        ],
    }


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

    records_by_descriptor: dict[int, list[dict]] = defaultdict(list)
    for mode_id in range(MODE_COUNT):
        mode = parse_mode(words, mode_id, ptrs[mode_id], descriptor_ids)
        for record in ordinary_records(mode) + compact_records(mode):
            records_by_descriptor[record["descriptor_word"]].append({
                "mode_id": mode_id,
                **record,
            })

    receivers = []
    for descriptor_word, desc in sorted(descs.items()):
        handler = handler_for_event(desc, EVENT_2034)
        if handler is None:
            continue

        report = method_report(
            words,
            handler["target_word"],
            method_starts,
            descriptor_ids,
        )
        raw = raw_handler_evidence(
            words,
            handler["target_word"],
            method_starts,
        )
        records = records_by_descriptor.get(descriptor_word, [])

        calls = {
            row["target_word"]: row["refs"]
            for row in report["top_calls"]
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

        ordinary = [
            row for row in records
            if row["section"] != "0x4443_compact_head"
        ]

        receivers.append({
            "descriptor_word": descriptor_word,
            "instance_words": desc["instance_words"],
            "handler_word": handler["target_word"],
            "record_count": len(records),
            "ordinary_record_count": len(ordinary),
            "modes": sorted({row["mode_id"] for row in records}),
            "resource_type_ids": counter_rows(
                row["field0"] for row in ordinary
            ),
            "x_values": counter_rows(
                row["field1"] for row in ordinary
            ),
            "y_values": counter_rows(
                row["field2"] for row in ordinary
            ),
            "field3_values": counter_rows(
                row["field3"] for row in ordinary
            ),
            "field4_values": counter_rows(
                row["field4"] for row in ordinary
            ),
            "serialized_records": records,
            "handler": {
                "summary": report,
                "raw_evidence": raw,
                "related_services": related,
            },
        })

    receivers.sort(
        key=lambda row: (
            -row["record_count"],
            row["descriptor_word"],
        )
    )

    report = {
        "event_id": EVENT_2034,
        "generic_receiver_descriptor_word": 0xBB92,
        "generic_receiver_handler_word": 0x26C78,
        "receiver_count": len(receivers),
        "receivers": receivers,
        "proof_goal": (
            "Identify the receiver-owned target key only when handler access "
            "patterns and serialized-field evidence agree across unrelated "
            "0x2034 receiver classes. Keep subcommands 4/5/6 numeric until "
            "their effects are independently proven."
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

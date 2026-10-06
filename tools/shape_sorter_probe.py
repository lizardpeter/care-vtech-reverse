#!/usr/bin/env python3
"""Focused evidence probe for Shape Sorter / class BAB8.

This intentionally does not assign semantic names to 0x2004 or 0x2010.
It gathers the evidence needed to do that safely:

- exact BAB8 descriptor, constructor/destructor, and event handlers;
- per-method CFG, calls, globals, child creation, and sent-event sites;
- every receiver for 0x2004/0x2010 across the recovered class corpus;
- exact direct-memory access PCs and nearby raw words inside BAB8;
- immediate constants used by each BAB8 method;
- the common 0x2B4B5 initializer analysis;
- all serialized BAB8/BE45 records for modes 0x14..0x17 from both resource
  object sections;
- cross-record variation for fields 0..4.

Run this against the authoritative 92180-US LOW/logical image.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from activity_state_map import (
    all_method_starts,
    class_report,
    descriptor_map,
    direct_mem,
    method_report,
    walk_method,
)
from class_descriptors import immediate16_load, words_from
from object_tables import parse_mode, pointers
from unsp_cfg import decode_control

BAB8 = 0xBAB8
BE45 = 0xBE45
SHAPE_MODES = (0x14, 0x15, 0x16, 0x17)
SHAPE_INITIALIZER = 0x2B4B5
FOCUS_EVENTS = (0x2004, 0x2010)


def hex_words(words: list[int], start: int, radius: int = 4) -> dict:
    lo = max(0, start - radius)
    hi = min(len(words), start + radius + 1)
    return {
        "center_word": start,
        "start_word": lo,
        "end_word_exclusive": hi,
        "words": words[lo:hi],
    }


def method_raw_evidence(
    words: list[int],
    start: int,
    method_starts: set[int],
) -> dict:
    pcs = walk_method(words, start, method_starts)

    memory_sites = []
    immediates = Counter()
    instructions = []
    control_edges = []
    for pc in sorted(pcs):
        ins = decode_control(words, pc)
        raw = words[pc:pc + ins.words]
        instructions.append({
            "pc_word": pc,
            "raw_words": raw,
            "kind": ins.kind,
            "target_word": ins.target,
            "valid": ins.valid,
        })
        if ins.kind in (
            "call", "goto", "indirect_goto", "retf", "reti",
            "jb", "jae", "jge", "jl", "jne", "je", "jpl", "jmi",
            "jbe", "ja", "jle", "jg", "jvc", "jvs", "jmp",
        ):
            control_edges.append({
                "from_word": pc,
                "to_word": ins.target,
                "kind": ins.kind,
            })

        mem = direct_mem(words, pc)
        if mem is not None:
            memory_sites.append({
                "pc_word": pc,
                **mem,
                "context": hex_words(words, pc),
            })

        imm = immediate16_load(words, pc)
        if imm is not None:
            immediates[imm] += 1

    return {
        "entry_word": start,
        "instruction_starts": len(pcs),
        "instructions": instructions,
        "control_edges": control_edges,
        "memory_sites": memory_sites,
        "immediate16_values": [
            {"value": value, "refs": refs}
            for value, refs in immediates.most_common()
        ],
        "small_immediate16_values": [
            {"value": value, "refs": refs}
            for value, refs in immediates.most_common()
            if value <= 0x03FF
        ],
    }


def handler_for_event(desc: dict, event_id: int) -> dict | None:
    for handler in desc["handlers"]:
        if not handler.get("null") and handler["event_id"] == event_id:
            return handler
    return None


def all_receivers(descs: dict[int, dict], event_id: int) -> list[dict]:
    rows = []
    for descriptor_word, desc in sorted(descs.items()):
        handler = handler_for_event(desc, event_id)
        if handler is not None:
            rows.append({
                "descriptor_word": descriptor_word,
                "handler_word": handler["target_word"],
            })
    return rows


def serialized_records_for_descriptor(mode: dict, descriptor_word: int) -> list[dict]:
    rows = []

    section = mode["section_4443"]
    if section is not None:
        head = section["compact_head"]
        if head["descriptor_word"] == descriptor_word:
            rows.append({
                "section": "0x4443_compact_head",
                "record_word": section["start_word"],
                "field0": head["field0"],
                "field1": head["field1"],
                "field2": None,
                "field3": None,
                "field4": None,
                "descriptor_word": descriptor_word,
            })
        for record in section["regular_records"]:
            if record["descriptor_word"] == descriptor_word:
                rows.append({"section": "0x4443", **record})

    for record in mode["section_4643"]["records"]:
        if record["descriptor_word"] == descriptor_word:
            rows.append({"section": "0x4643", **record})

    return rows


def field_variation(records: list[dict]) -> dict:
    out = {}
    for field in ("field0", "field1", "field2", "field3", "field4"):
        values = sorted({
            record[field]
            for record in records
            if record.get(field) is not None
        })
        out[field] = {
            "distinct_count": len(values),
            "values": values,
        }
    return out


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    descriptor_ids = set(descs)
    method_starts = all_method_starts(descs)

    bab8 = descs.get(BAB8)
    if bab8 is None:
        raise SystemExit("BAB8 descriptor not recovered")

    bab8_report = class_report(words, bab8, method_starts, descriptor_ids)
    for method in bab8_report["methods"]:
        method["raw_evidence"] = method_raw_evidence(
            words, method["target"], method_starts
        )

    initializer = method_report(
        words,
        SHAPE_INITIALIZER,
        method_starts,
        descriptor_ids,
    )
    initializer["raw_evidence"] = method_raw_evidence(
        words, SHAPE_INITIALIZER, method_starts
    )

    ptrs = pointers(words)
    modes = []
    all_bab8_records = []
    for mode_id in SHAPE_MODES:
        mode = parse_mode(words, mode_id, ptrs[mode_id], descriptor_ids)
        bab8_records = serialized_records_for_descriptor(mode, BAB8)
        be45_records = serialized_records_for_descriptor(mode, BE45)
        all_bab8_records.extend(
            [{"mode_id": mode_id, **record} for record in bab8_records]
        )
        modes.append({
            "mode_id": mode_id,
            "resource_block_word": mode["resource_block_word"],
            "bab8_count": len(bab8_records),
            "bab8_records": bab8_records,
            "be45_count": len(be45_records),
            "be45_records": be45_records,
            "section_4443_count": (
                mode["section_4443"]["count"]
                if mode["section_4443"] is not None
                else 0
            ),
            "section_4643_count": mode["section_4643"]["count"],
        })

    focus = {}
    for event_id in FOCUS_EVENTS:
        handler = handler_for_event(bab8, event_id)
        focus[f"0x{event_id:04X}"] = {
            "bab8_receives": handler is not None,
            "bab8_handler_word": handler["target_word"] if handler else None,
            "all_receivers": all_receivers(descs, event_id),
            "bab8_send_sites": [
                {
                    "method_role": method["role"],
                    "source_handler_event": method["event_id"],
                    "method_word": method["target"],
                    **send,
                }
                for method in bab8_report["methods"]
                for send in method["event_sends"]
                if send["event_id"] == event_id
            ],
            "initializer_send_sites": [
                send
                for send in initializer["event_sends"]
                if send["event_id"] == event_id
            ],
        }

    report = {
        "method": (
            "validated BAB8 class descriptor + conservative intra-method CFG + "
            "exact event send/receive sites + both serialized resource sections"
        ),
        "shape_sorter_modes": list(SHAPE_MODES),
        "bab8_descriptor_word": BAB8,
        "be45_descriptor_word": BE45,
        "initializer_word": SHAPE_INITIALIZER,
        "bab8": bab8_report,
        "initializer": initializer,
        "focus_events": focus,
        "modes": modes,
        "bab8_record_count_across_four_modes": len(all_bab8_records),
        "bab8_field_variation": field_variation(all_bab8_records),
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Bind shared SPG2xx graphics service call sites back to game/runtime owners.

The hardware-side renderer is substantially reconstructed. The remaining
Care Bears-specific task is to identify which mode/class setup paths supply the
Page 1/Page 2/palette state.

This probe inventories direct calls to the proven graphics services and joins
those call sites to:
- recovered class constructor/destructor/event-handler CFGs;
- 39-entry mode-registry secondary callbacks;
- raw nearby instruction/immediate/memory context.

No scene name is inferred automatically.
"""
from __future__ import annotations

import argparse
import json
from collections import defaultdict
from pathlib import Path

from activity_state_map import (
    all_method_starts,
    descriptor_map,
    direct_mem,
    walk_method,
)
from class_descriptors import immediate16_load, words_from
from mode_registry import MODE_COUNT, MODE_RECORD_WORDS, MODE_TABLE, far
from unsp_cfg import decode_control

CODE_LO = 0x8000
CODE_HI = 0x2BC00

GRAPHICS_SERVICES = {
    0x1A145: "graphics_subsystem_init",
    0x1A07A: "page1_layer_setup",
    0x1A266: "page2_layer_setup",
    0x1A10F: "load_palette_256",
    0x1A127: "load_palette_bank_16",
    0x1A388: "palette_set_transparency",
    0x1A396: "palette_write_entry",
    0x1A3A4: "disable_page1",
    0x1A3B5: "disable_page2",
    0x1A6B0: "fill_palette",
}


def context(words: list[int], pc: int, before: int = 18, after: int = 4) -> dict:
    lo = max(0, pc - before)
    hi = min(len(words), pc + after + 1)
    return {
        "start_word": lo,
        "end_word_exclusive": hi,
        "words": words[lo:hi],
    }


def mode_secondary_callbacks(words: list[int]) -> list[dict]:
    rows = []
    for index in range(MODE_COUNT):
        p = MODE_TABLE + index * MODE_RECORD_WORDS
        rec = words[p:p + MODE_RECORD_WORDS]
        if len(rec) != MODE_RECORD_WORDS:
            break
        secondary = far(rec[3], rec[4]) if rec[3] or rec[4] else None
        if secondary is not None:
            rows.append({
                "table_index": index,
                "mode_id": rec[0],
                "callback_word": secondary,
            })
    return rows


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    method_starts = all_method_starts(descs)

    owner_by_pc: dict[int, list[dict]] = defaultdict(list)

    for descriptor_word, desc in descs.items():
        methods = [
            ("constructor", None, desc["constructor_target_word"]),
            ("destructor", None, desc["destructor_target_word"]),
        ]
        methods.extend(
            ("event", h["event_id"], h["target_word"])
            for h in desc["handlers"]
            if not h.get("null")
        )

        for role, event_id, start in methods:
            for pc in walk_method(words, start, method_starts):
                owner_by_pc[pc].append({
                    "kind": "class_method",
                    "descriptor_word": descriptor_word,
                    "method_role": role,
                    "event_id": event_id,
                    "method_word": start,
                })

    secondaries = mode_secondary_callbacks(words)
    for callback in secondaries:
        for pc in walk_method(words, callback["callback_word"], method_starts):
            owner_by_pc[pc].append({
                "kind": "mode_secondary_callback",
                **callback,
            })

    calls = []
    by_service: dict[int, list[dict]] = defaultdict(list)

    for pc in range(CODE_LO, min(CODE_HI, len(words) - 1)):
        ins = decode_control(words, pc)
        if ins.kind != "call" or ins.target not in GRAPHICS_SERVICES:
            continue

        immediates = []
        memory = []
        for q in range(max(CODE_LO, pc - 20), pc):
            imm = immediate16_load(words, q)
            if imm is not None:
                immediates.append({"pc_word": q, "value": imm})
            mem = direct_mem(words, q)
            if mem is not None:
                memory.append({"pc_word": q, **mem})

        row = {
            "call_word": pc,
            "service_word": ins.target,
            "service_name": GRAPHICS_SERVICES[ins.target],
            "owners": owner_by_pc.get(pc, []),
            "nearby_immediates": immediates,
            "nearby_memory": memory,
            "context": context(words, pc),
        }
        calls.append(row)
        by_service[ins.target].append(row)

    report = {
        "method": (
            "direct µ'nSP call recovery + class method CFG ownership + "
            "39-mode secondary callback CFG ownership"
        ),
        "graphics_services": [
            {"service_word": word, "name": name}
            for word, name in GRAPHICS_SERVICES.items()
        ],
        "mode_secondary_callbacks": secondaries,
        "direct_call_count": len(calls),
        "calls": calls,
        "by_service": [
            {
                "service_word": service,
                "service_name": GRAPHICS_SERVICES[service],
                "call_count": len(rows),
                "calls": rows,
            }
            for service, rows in sorted(by_service.items())
        ],
        "unowned_calls": [
            row for row in calls
            if not row["owners"]
        ],
        "proof_goal": (
            "Promote a Care Bears scene binding only when mode/class ownership "
            "and call-site parameter evidence identify the page/palette setup "
            "without relying on address proximity alone."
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

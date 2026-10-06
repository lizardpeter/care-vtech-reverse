#!/usr/bin/env python3
"""Focused ABI probe for shared runtime event dispatcher 0x1C278.

The semantic event vocabulary is strong, but register/stack argument placement
is intentionally unresolved. This probe gathers the missing evidence:

- full dispatcher CFG and low-RAM accesses;
- every direct call site in gameplay/runtime code;
- a raw instruction window before each call;
- nearby immediate event IDs that correspond to recovered class receivers;
- nearby immediate values that may be payload words;
- call-site clustering by event ID so register/push idioms can be compared
  across zero-payload lifecycle events and known-payload events like 0x2003.

No register role is named automatically.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from activity_state_map import direct_mem
from class_descriptors import immediate16_load, scan_descriptors, words_from
from unsp_cfg import decode_control, walk

DISPATCHER = 0x1C278
CODE_LO = 0x8000
CODE_HI = 0x2BC00


def context(words: list[int], pc: int, before: int = 20, after: int = 4) -> dict:
    lo = max(0, pc - before)
    hi = min(len(words), pc + after + 1)
    return {
        "call_word": pc,
        "start_word": lo,
        "end_word_exclusive": hi,
        "words": words[lo:hi],
    }


def recovered_events(words: list[int]) -> set[int]:
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, CODE_LO, CODE_HI
    )
    return {
        handler["event_id"]
        for descriptor in descriptors
        for handler in descriptor["handlers"]
        if not handler.get("null")
    }


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    known_events = recovered_events(words)

    cfg = walk(words, [DISPATCHER], include_instruction_words=True)
    pcs = set(cfg["instruction_words"])

    dispatcher_globals = Counter()
    dispatcher_memory_sites = []
    dispatcher_calls = Counter()
    for pc in sorted(pcs):
        mem = direct_mem(words, pc)
        if mem is not None and mem["address"] < 0x2800:
            dispatcher_globals[(mem["access"], mem["address"])] += 1
            dispatcher_memory_sites.append({
                "pc_word": pc,
                **mem,
                "context": context(words, pc, 6, 6),
            })

        ins = decode_control(words, pc)
        if ins.kind == "call" and ins.target is not None:
            dispatcher_calls[ins.target] += 1

    call_sites = []
    by_event: dict[int, list[dict]] = defaultdict(list)
    unresolved_sites = []
    for pc in range(max(0, CODE_LO), min(CODE_HI, len(words))):
        ins = decode_control(words, pc)
        if ins.kind != "call" or ins.target != DISPATCHER:
            continue

        immediate_rows = []
        event_hits = []
        for q in range(max(0, pc - 20), pc):
            imm = immediate16_load(words, q)
            if imm is None:
                continue
            row = {"load_word": q, "value": imm}
            immediate_rows.append(row)
            if imm in known_events or imm in {
                0x0001, 0x0100, 0x0101, 0x0102, 0x0103,
                0x2003, 0x2034,
                0x2101, 0x2102, 0x2103, 0x2104, 0x2105, 0x2107, 0x2108,
            }:
                event_hits.append(row)

        selected_event = event_hits[-1]["value"] if event_hits else None
        row = {
            **context(words, pc),
            "nearby_immediates": immediate_rows,
            "event_candidates": event_hits,
            "selected_nearest_event": selected_event,
        }
        call_sites.append(row)
        if selected_event is None:
            unresolved_sites.append(row)
        else:
            by_event[selected_event].append(row)

    report = {
        "dispatcher_word": DISPATCHER,
        "dispatcher_cfg": {
            "instruction_starts": cfg["instruction_starts"],
            "instruction_words": cfg["instruction_words"],
            "stops": cfg["stops"],
            "direct_calls": [
                {"target_word": target, "refs": refs}
                for target, refs in dispatcher_calls.most_common()
            ],
            "global_refs": [
                {"access": rw, "address": addr, "refs": refs}
                for (rw, addr), refs in dispatcher_globals.most_common()
            ],
            "memory_sites": dispatcher_memory_sites,
        },
        "direct_call_site_count": len(call_sites),
        "call_sites": call_sites,
        "call_sites_by_event": [
            {
                "event_id": event,
                "call_site_count": len(rows),
                "call_sites": rows,
            }
            for event, rows in sorted(by_event.items())
        ],
        "unresolved_call_sites": unresolved_sites,
        "proof_goal": (
            "Infer dispatcher argument/register/stack roles only from repeated "
            "instruction patterns that remain consistent across lifecycle, "
            "input, 0x2003 transition, and 0x2034 targeted-command senders."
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

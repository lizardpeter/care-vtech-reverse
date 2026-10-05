#!/usr/bin/env python3
"""Generate a semantic activity/state inventory for Care Bears V.Smile.

This builds on the recovered class descriptors and conservative µ'nSP CFG.
For each known gameplay class it records:
- constructor/destructor/event methods
- direct calls
- direct global-memory reads/writes
- object creations with constant class descriptors
- directly sent 0x20xx/0x21xx events

The output is intentionally evidence-oriented: globals retain numeric addresses
unless a meaning is independently proven.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict, deque
from pathlib import Path

from class_descriptors import OBJECT_CREATE, immediate16_load, scan_descriptors, words_from
from unsp_cfg import decode_control

EVENT_DISPATCH = 0x1C278

ACTIVITIES = {
    "friend_bear_matching": {
        "modes": [0x0A],
        "classes": [0xB5D3],
        "known_state": {
            "0x0028": "live current pair/progress index; compared directly with 0x002A for completion",
            "0x002A": "target_pair_count (9 easy / 15 difficult)",
        },
    },
    "share_bear_shapes_colors": {
        "modes": [0x0B, 0x0C],
        "classes": [0xB500],
        "secondary_entrypoints": [0x1129B],
        "known_state": {
            "0x0080": "generated-object count/index candidate; initialized to zero and incremented",
            "0x0081": "second generated-object count/index candidate; initialized to zero and incremented",
            "0x0093": "bitmask consumed by B500 event logic",
            "0x0080-0x0095": "Share gameplay global state block; remaining fields still being named",
        },
    },
    "tenderheart_bear_colors": {
        "modes": [0x0E],
        "classes": [0xBD91, 0xB5AB, 0xB6BD],
        "known_state": {
            "instance(BD91)+1": "missing-color target count (4 easy / 6 difficult)",
            "0x0008-0x0011": "rainbow/color shared global state block",
        },
    },
    "bedtime_bear_numbers_counting": {
        "modes": [0x0D],
        "classes": [0xB7B9],
        "known_state": {
            "0x0057": "requested Star-Buddy number (8..10 easy / 11..20 difficult)",
            "0x0064-0x0067": "population/object state used heavily by B7B9",
        },
    },
    "funshine_bear_letters": {
        "modes": [0x06, 0x08],
        "classes": [0xBAEA],
        "known_state": {
            "0x0020": "target_letter_count (12 easy / 16 difficult)",
            "0x001B-0x001C": "per-letter/object state written repeatedly",
        },
    },
    "alphabet_adventure": {
        "modes": [0x12],
        "classes": [0xBD1F],
        "secondary_entrypoints": [0x2AD74],
        "known_state": {
            "0x0008-0x0009": "Alphabet gameplay shared state",
            "0x008A": "player-1 / one-player live progress",
            "0x008B": "player-2 live progress when two-player bit 0x0002 is set",
            "initializer": "10 easy / 15 difficult Star Buddies",
        },
    },
    "number_matching": {
        "modes": [0x18, 0x19],
        "classes": [0xBA2C, 0xBBC2],
        "secondary_entrypoints": [0x25316],
        "known_state": {
            "initializer": "6 easy / 9 difficult pairs",
            "player_setup": "0x2536E runs once; runs a second time when settings bit 0x0002 is set",
        },
    },
    "shape_sorter": {
        "modes": [0x14, 0x15, 0x16, 0x17],
        "classes": [0xBAB8],
        "secondary_entrypoints": [0x2B4B5],
        "known_state": {
            "0x0010-0x0011": "shared far/object state read by falling-shape objects",
        },
    },
    "color_champion": {
        "modes": [0x13],
        "classes": [0xB9D8],
        "known_state": {
            "0x0033": "round target (6 easy / 10 difficult)",
            "0x0034": "live completed-round count; compared directly with 0x0033 for completion",
            "0x0035": "separate one-word state flag",
            "0x0043": "player-1 state on proven paired-player path",
            "0x0044": "player-2 state when settings bit 0x0002 is set",
            "0x0045": "difficulty-dependent color/gameplay state: 4 easy / 1 difficult",
            "0x0042": "activity state/counter used repeatedly",
        },
    },
}

def direct_mem(words: list[int], pc: int) -> dict | None:
    if pc + 1 >= len(words):
        return None
    op = words[pc]
    op0 = op >> 12
    op1 = (op >> 6) & 7
    opn = (op >> 3) & 7
    if op0 < 14 and op1 == 4 and opn in (2, 3):
        return {
            "address": words[pc + 1],
            "access": "write" if opn == 3 or op0 == 13 else "read",
        }
    return None

def descriptor_map(words: list[int]) -> dict[int, dict]:
    ds = scan_descriptors(words, 0xB000, 0xC000, 0xB000, 0xD000, 0x8000, 0x2BC00)
    return {d["descriptor_word"]: d for d in ds}

def all_method_starts(descs: dict[int, dict]) -> set[int]:
    out = set()
    for d in descs.values():
        out.add(d["constructor_target_word"])
        out.add(d["destructor_target_word"])
        for h in d["handlers"]:
            if not h.get("null"):
                out.add(h["target_word"])
    return out

def walk_method(words: list[int], start: int, method_starts: set[int], limit: int = 16000) -> set[int]:
    todo = deque([start])
    seen: set[int] = set()
    while todo and len(seen) < limit:
        pc = todo.popleft()
        while 0 <= pc < len(words) and pc not in seen:
            if pc != start and pc in method_starts:
                break
            ins = decode_control(words, pc)
            if not ins.valid:
                break
            seen.add(pc)
            if ins.kind == "call":
                pc += ins.words
                continue
            if ins.kind == "goto":
                if ins.target is not None and 0 <= ins.target < len(words) and ins.target not in method_starts:
                    todo.append(ins.target)
                break
            if ins.kind.startswith("j"):
                if ins.target is not None and 0 <= ins.target < len(words) and ins.target not in method_starts:
                    todo.append(ins.target)
                if ins.kind == "jmp":
                    break
                pc += ins.words
                continue
            if ins.kind in ("retf", "reti"):
                break
            pc += ins.words
    return seen

def nearby_descriptor(words: list[int], pcs: set[int], call_pc: int, descriptor_ids: set[int], back: int = 24) -> int | None:
    hits = []
    for q in pcs:
        if call_pc - back <= q < call_pc:
            imm = immediate16_load(words, q)
            if imm in descriptor_ids:
                hits.append((q, imm))
    return max(hits)[1] if hits else None

def nearby_event_evidence(
    words: list[int], pcs: set[int], call_pc: int, back: int = 20
) -> dict | None:
    hits = []
    for q in pcs:
        if call_pc - back <= q < call_pc:
            imm = immediate16_load(words, q)
            if imm is not None and 0x2000 <= imm <= 0x21FF:
                hits.append((q, imm))
    if not hits:
        return None
    load_word, event_id = max(hits)
    return {
        "event_id": event_id,
        "load_word": load_word,
        "dispatch_word": call_pc,
    }


def nearby_event(words: list[int], pcs: set[int], call_pc: int, back: int = 20) -> int | None:
    evidence = nearby_event_evidence(words, pcs, call_pc, back)
    return evidence["event_id"] if evidence is not None else None

def method_report(words: list[int], start: int, method_starts: set[int], descriptor_ids: set[int]) -> dict:
    pcs = walk_method(words, start, method_starts)
    calls = Counter()
    globals_ = Counter()
    creates = []
    events = []
    event_sends = []
    for pc in sorted(pcs):
        ins = decode_control(words, pc)
        if ins.kind == "call" and ins.target is not None:
            calls[ins.target] += 1
            if ins.target == OBJECT_CREATE:
                creates.append(nearby_descriptor(words, pcs, pc, descriptor_ids))
            if ins.target == EVENT_DISPATCH:
                evidence = nearby_event_evidence(words, pcs, pc)
                if evidence is not None:
                    events.append(evidence["event_id"])
                    event_sends.append(evidence)
        mem = direct_mem(words, pc)
        if mem is not None and mem["address"] < 0x2800:
            globals_[(mem["access"], mem["address"])] += 1

    return {
        "entry_word": start,
        "instruction_starts": len(pcs),
        "top_calls": [
            {"target_word": t, "refs": n}
            for t, n in calls.most_common(20)
        ],
        "global_refs": [
            {"access": rw, "address": addr, "refs": n}
            for (rw, addr), n in globals_.most_common()
        ],
        "created_descriptors": creates,
        "sent_events": sorted(set(events)),
        "event_sends": event_sends,
    }

def class_report(words: list[int], d: dict, method_starts: set[int], descriptor_ids: set[int]) -> dict:
    methods = [
        {"role": "constructor", "event_id": None, "target": d["constructor_target_word"]},
        {"role": "destructor", "event_id": None, "target": d["destructor_target_word"]},
    ]
    for h in d["handlers"]:
        if not h.get("null"):
            methods.append({"role": "event", "event_id": h["event_id"], "target": h["target_word"]})

    rows = []
    for m in methods:
        r = method_report(words, m["target"], method_starts, descriptor_ids)
        rows.append({**m, **r})

    aggregate_globals = Counter()
    aggregate_creates = Counter()
    aggregate_events = set()
    for m in rows:
        for g in m["global_refs"]:
            aggregate_globals[(g["access"], g["address"])] += g["refs"]
        for child in m["created_descriptors"]:
            aggregate_creates[child] += 1
        aggregate_events.update(m["sent_events"])

    return {
        "descriptor_word": d["descriptor_word"],
        "instance_words": d["instance_words"],
        "handler_count": d["handler_count"],
        "constructor_target_word": d["constructor_target_word"],
        "destructor_target_word": d["destructor_target_word"],
        "aggregate_global_refs": [
            {"access": rw, "address": addr, "refs": n}
            for (rw, addr), n in aggregate_globals.most_common()
        ],
        "aggregate_created_descriptors": [
            {"descriptor_word": child, "sites": n}
            for child, n in aggregate_creates.most_common()
        ],
        "aggregate_sent_events": sorted(aggregate_events),
        "methods": rows,
    }

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    method_starts = all_method_starts(descs)
    descriptor_ids = set(descs)

    out = {
        "method": "known activity mapping + validated class descriptors + conservative intra-method CFG",
        "descriptor_count": len(descs),
        "activities": {},
    }
    for name, meta in ACTIVITIES.items():
        classes = []
        for dword in meta["classes"]:
            d = descs.get(dword)
            classes.append(
                class_report(words, d, method_starts, descriptor_ids)
                if d is not None
                else {"descriptor_word": dword, "error": "descriptor_not_found"}
            )

        secondaries = [
            method_report(words, ep, method_starts, descriptor_ids)
            for ep in meta.get("secondary_entrypoints", [])
        ]
        out["activities"][name] = {
            "modes": meta["modes"],
            "known_state": meta["known_state"],
            "classes": classes,
            "secondary_entrypoints": secondaries,
        }

    encoded = json.dumps(out, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

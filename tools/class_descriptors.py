#!/usr/bin/env python3
"""Recover V.Smile object/class descriptors and direct instantiation sites.

Care Bears stores class metadata as:
  [instance_words, handler_count, ctor_slot, dtor_slot,
   event_id, handler_slot, ...]

A declared event entry may be the explicit null pair (0, 0).  These are real
records used by several descriptors and must not invalidate the class.

Each *_slot points to a two-word far function pointer:
  [segment, offset] -> (segment << 16) | offset

The object creation routine is at µ'nSP word 0x212CC.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

OBJECT_CREATE = 0x212CC
CALL_OBJECT_CREATE = (0xF042, 0x12CC)

def words_from(data: bytes) -> list[int]:
    return [
        int.from_bytes(data[i:i + 2], "little")
        for i in range(0, len(data) - 1, 2)
    ]

def far_target(words: list[int], slot: int) -> int | None:
    if not (0 <= slot + 1 < len(words)):
        return None
    return (words[slot] << 16) | words[slot + 1]

def parse_descriptor(
    words: list[int],
    start: int,
    slot_lo: int,
    slot_hi: int,
    code_lo: int,
    code_hi: int,
    max_handlers: int = 16,
) -> dict | None:
    if start + 4 >= len(words):
        return None

    instance_words = words[start]
    handler_count = words[start + 1]
    if not (1 <= instance_words <= 0x100 and 1 <= handler_count <= max_handlers):
        return None

    ctor_slot = words[start + 2]
    dtor_slot = words[start + 3]
    pairs: list[tuple[int, int]] = []
    p = start + 4
    for _ in range(handler_count):
        if p + 1 >= len(words):
            return None
        pairs.append((words[p], words[p + 1]))
        p += 2

    # Constructor/destructor are always live far-pointer slots.
    if not (slot_lo <= ctor_slot < slot_hi and slot_lo <= dtor_slot < slot_hi):
        return None
    ctor_target = far_target(words, ctor_slot)
    dtor_target = far_target(words, dtor_slot)
    if not (
        ctor_target is not None and code_lo <= ctor_target < code_hi
        and dtor_target is not None and code_lo <= dtor_target < code_hi
    ):
        return None

    handlers = []
    for event_id, slot in pairs:
        if event_id == 0 and slot == 0:
            handlers.append({
                "event_id": 0,
                "slot_word": 0,
                "target_word": None,
                "null": True,
            })
            continue
        if not (slot_lo <= slot < slot_hi):
            return None
        target = far_target(words, slot)
        if target is None or not (code_lo <= target < code_hi):
            return None
        handlers.append({
            "event_id": event_id,
            "slot_word": slot,
            "target_word": target,
            "null": False,
        })

    return {
        "descriptor_word": start,
        "descriptor_byte": start * 2,
        "instance_words": instance_words,
        "handler_count": handler_count,
        "constructor_slot_word": ctor_slot,
        "constructor_target_word": ctor_target,
        "destructor_slot_word": dtor_slot,
        "destructor_target_word": dtor_target,
        "handlers": handlers,
    }

def scan_descriptors(
    words: list[int],
    scan_lo: int,
    scan_hi: int,
    slot_lo: int,
    slot_hi: int,
    code_lo: int,
    code_hi: int,
) -> list[dict]:
    out = []
    for start in range(scan_lo, min(scan_hi, len(words))):
        d = parse_descriptor(words, start, slot_lo, slot_hi, code_lo, code_hi)
        if d is not None:
            out.append(d)
    return out

def object_create_calls(words: list[int]) -> list[int]:
    a, b = CALL_OBJECT_CREATE
    return [
        pc
        for pc in range(len(words) - 1)
        if words[pc] == a and words[pc + 1] == b
    ]

def immediate16_load(words: list[int], pc: int) -> int | None:
    if pc + 1 >= len(words):
        return None
    op = words[pc]
    op0 = op >> 12
    op1 = (op >> 6) & 7
    opn = (op >> 3) & 7
    # ALU load, 16-bit immediate.
    if op0 == 9 and op1 == 4 and opn == 1:
        return words[pc + 1]
    return None

def direct_instantiations(
    words: list[int], calls: list[int], descriptors: set[int], back_words: int = 16
) -> list[dict]:
    rows = []
    for call in calls:
        hits = []
        for pc in range(max(0, call - back_words), call):
            imm = immediate16_load(words, pc)
            if imm in descriptors:
                hits.append((pc, imm))
        if hits:
            load_pc, descriptor = hits[-1]
            rows.append({
                "call_word": call,
                "call_byte": call * 2,
                "descriptor_word": descriptor,
                "descriptor_byte": descriptor * 2,
                "load_word": load_pc,
                "load_byte": load_pc * 2,
            })
    return rows

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW ROM or logical cartridge image")
    ap.add_argument("--descriptor-start", type=lambda x:int(x,0), default=0xB000)
    ap.add_argument("--descriptor-end", type=lambda x:int(x,0), default=0xC000)
    ap.add_argument("--slot-start", type=lambda x:int(x,0), default=0xB000)
    ap.add_argument("--slot-end", type=lambda x:int(x,0), default=0xD000)
    ap.add_argument("--code-start", type=lambda x:int(x,0), default=0x8000)
    ap.add_argument("--code-end", type=lambda x:int(x,0), default=0x2BC00)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descriptors = scan_descriptors(
        words,
        args.descriptor_start, args.descriptor_end,
        args.slot_start, args.slot_end,
        args.code_start, args.code_end,
    )
    starts = {d["descriptor_word"] for d in descriptors}
    calls = object_create_calls(words)
    inst = direct_instantiations(words, calls, starts)
    counts = Counter(row["descriptor_word"] for row in inst)

    report = {
        "method": "validated class-descriptor scan plus direct object-create call-site recovery",
        "object_create_word": OBJECT_CREATE,
        "descriptor_count": len(descriptors),
        "direct_object_create_call_sites": len(calls),
        "direct_calls_with_constant_descriptor_recovered": len(inst),
        "distinct_directly_instantiated_descriptors": len(counts),
        "most_directly_instantiated": [
            {"descriptor_word": d, "calls": n}
            for d, n in counts.most_common()
        ],
        "descriptors": descriptors,
        "direct_instantiations": inst,
    }
    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

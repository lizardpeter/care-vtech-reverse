#!/usr/bin/env python3
"""Focused reverse probe for the retail object runtime ABI.

Targets:
  0x212CC  central object creation
  0x212BB  bulk active-object teardown
  0x21338  owned-child handle release

The C++ reconstruction deliberately keeps ObjectHandle opaque today. This tool
collects the evidence needed to recover its table/index encoding:

- complete reachable instruction starts for each service;
- direct low-RAM reads/writes with exact PCs and nearby raw words;
- immediate constants and class-descriptor-range constants;
- direct call graph rooted at each service;
- every direct caller in the recoverable code range;
- globals shared by create / bulk teardown / owned release.

It does not assign handle/table field names automatically.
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
    walk_method,
)
from class_descriptors import immediate16_load, words_from
from unsp_cfg import decode_control, walk

SERVICES = {
    "object_create": 0x212CC,
    "bulk_teardown": 0x212BB,
    "release_owned": 0x21338,
}

CODE_LO = 0x8000
CODE_HI = 0x2BC00


def context(words: list[int], pc: int, radius: int = 6) -> dict:
    lo = max(0, pc - radius)
    hi = min(len(words), pc + radius + 1)
    return {
        "center_word": pc,
        "start_word": lo,
        "end_word_exclusive": hi,
        "words": words[lo:hi],
    }




def build_method_owner_index(words: list[int]) -> dict[int, list[dict]]:
    descs = descriptor_map(words)
    method_starts = all_method_starts(descs)
    owners: dict[int, list[dict]] = defaultdict(list)

    for descriptor_word, desc in descs.items():
        methods = [
            ("constructor", None, desc["constructor_target_word"]),
            ("destructor", None, desc["destructor_target_word"]),
        ]
        methods.extend(
            ("event", handler["event_id"], handler["target_word"])
            for handler in desc["handlers"]
            if not handler.get("null")
        )

        for role, event_id, method_word in methods:
            pcs = walk_method(words, method_word, method_starts)
            owner = {
                "descriptor_word": descriptor_word,
                "method_role": role,
                "event_id": event_id,
                "method_word": method_word,
            }
            for pc in pcs:
                owners[pc].append(owner)

    return owners

def direct_callers(
    words: list[int],
    target: int,
    owner_index: dict[int, list[dict]],
) -> list[dict]:
    rows = []
    for pc in range(max(0, CODE_LO), min(CODE_HI, len(words))):
        ins = decode_control(words, pc)
        if ins.kind == "call" and ins.target == target:
            rows.append({
                "call_word": pc,
                "owners": owner_index.get(pc, []),
                "context": context(words, pc),
            })
    return rows


def service_report(
    words: list[int],
    name: str,
    root: int,
    owner_index: dict[int, list[dict]],
) -> dict:
    cfg = walk(words, [root], include_instruction_words=True)
    pcs = set(cfg["instruction_words"])

    globals_ = Counter()
    memory_sites = []
    immediates = Counter()
    calls = Counter()
    call_sites = []

    for pc in sorted(pcs):
        mem = direct_mem(words, pc)
        if mem is not None and mem["address"] < 0x2800:
            globals_[(mem["access"], mem["address"])] += 1
            memory_sites.append({
                "pc_word": pc,
                **mem,
                "context": context(words, pc),
            })

        imm = immediate16_load(words, pc)
        if imm is not None:
            immediates[imm] += 1

        ins = decode_control(words, pc)
        if ins.kind == "call" and ins.target is not None:
            calls[ins.target] += 1
            call_sites.append({
                "call_word": pc,
                "target_word": ins.target,
            })

    return {
        "name": name,
        "root_word": root,
        "instruction_starts": len(pcs),
        "instruction_words": sorted(pcs),
        "cfg_stops": cfg["stops"],
        "global_refs": [
            {"access": rw, "address": addr, "refs": refs}
            for (rw, addr), refs in globals_.most_common()
        ],
        "memory_sites": memory_sites,
        "immediate16_values": [
            {"value": value, "refs": refs}
            for value, refs in immediates.most_common()
        ],
        "descriptor_range_immediates": [
            {"value": value, "refs": refs}
            for value, refs in immediates.most_common()
            if 0xB000 <= value < 0xC000
        ],
        "direct_calls": [
            {"target_word": target, "refs": refs}
            for target, refs in calls.most_common()
        ],
        "direct_call_sites": call_sites,
        "direct_callers": direct_callers(words, root, owner_index),
    }


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    owner_index = build_method_owner_index(words)
    reports = {
        name: service_report(words, name, root, owner_index)
        for name, root in SERVICES.items()
    }

    global_services: dict[int, set[str]] = defaultdict(set)
    global_accesses: dict[int, Counter] = defaultdict(Counter)
    for name, report in reports.items():
        for row in report["global_refs"]:
            global_services[row["address"]].add(name)
            global_accesses[row["address"]][row["access"]] += row["refs"]

    shared = []
    for address, names in sorted(
        global_services.items(),
        key=lambda item: (-len(item[1]), item[0]),
    ):
        if len(names) < 2:
            continue
        shared.append({
            "address": address,
            "services": sorted(names),
            "read_refs": global_accesses[address]["read"],
            "write_refs": global_accesses[address]["write"],
        })

    report = {
        "method": (
            "conservative service-root CFG + exact direct-memory sites + "
            "immediate values + global direct-caller scan + class/method "
            "caller ownership attribution"
        ),
        "services": reports,
        "shared_low_ram_globals": shared,
        "proof_goal": (
            "Promote ObjectHandle encoding/table fields only when create, "
            "bulk teardown, and release-owned paths converge on the same "
            "low-RAM structure with consistent index/stride behavior."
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

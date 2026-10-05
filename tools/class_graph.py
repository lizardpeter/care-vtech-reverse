#!/usr/bin/env python3
"""Build a static class/event -> child-class creation graph.

The graph starts from validated class constructors/destructors/event handlers,
walks only intra-method control flow, and records direct calls to object creator
0x212CC when a nearby constant class descriptor is recoverable.

This intentionally reports only proven static creation edges.  Data-driven
factory calls remain separate.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict, deque
from pathlib import Path

from class_descriptors import (
    OBJECT_CREATE,
    immediate16_load,
    scan_descriptors,
    words_from,
)
from unsp_cfg import decode_control

def method_owners(descriptors: list[dict]) -> dict[int, list[dict]]:
    out: dict[int, list[dict]] = defaultdict(list)
    for d in descriptors:
        cls = d["descriptor_word"]
        out[d["constructor_target_word"]].append({
            "descriptor_word": cls, "role": "constructor", "event_id": None
        })
        out[d["destructor_target_word"]].append({
            "descriptor_word": cls, "role": "destructor", "event_id": None
        })
        for h in d["handlers"]:
            if h.get("null"):
                continue
            out[h["target_word"]].append({
                "descriptor_word": cls, "role": "event",
                "event_id": h["event_id"],
            })
    return out

def local_cfg(
    words: list[int], start: int, method_starts: set[int], max_insns: int = 10000
) -> set[int]:
    todo = deque([start])
    seen: set[int] = set()

    while todo and len(seen) < max_insns:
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
                if (
                    ins.target is not None
                    and ins.target not in method_starts
                    and 0 <= ins.target < len(words)
                ):
                    todo.append(ins.target)
                break

            if ins.kind.startswith("j"):
                if (
                    ins.target is not None
                    and ins.target not in method_starts
                    and 0 <= ins.target < len(words)
                ):
                    todo.append(ins.target)
                if ins.kind == "jmp":
                    break
                pc += ins.words
                continue

            if ins.kind in ("retf", "reti"):
                break

            pc += ins.words

    return seen

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW ROM or logical cartridge image")
    ap.add_argument("--back-words", type=int, default=24)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, 0x8000, 0x2BC00
    )
    descriptor_ids = {d["descriptor_word"] for d in descriptors}
    owners = method_owners(descriptors)
    starts = set(owners)

    rows = []
    unresolved = []
    for method in sorted(starts):
        pcs = local_cfg(words, method, starts)
        for pc in sorted(pcs):
            ins = decode_control(words, pc)
            if ins.kind != "call" or ins.target != OBJECT_CREATE:
                continue

            candidates = []
            for q in pcs:
                if pc - args.back_words <= q < pc:
                    imm = immediate16_load(words, q)
                    if imm in descriptor_ids:
                        candidates.append((q, imm))

            if not candidates:
                unresolved.append({
                    "method_word": method,
                    "call_word": pc,
                    "owners": owners[method],
                })
                continue

            load_pc, child = max(candidates)
            for owner in owners[method]:
                rows.append({
                    "parent_descriptor_word": owner["descriptor_word"],
                    "method_word": method,
                    "method_role": owner["role"],
                    "event_id": owner["event_id"],
                    "object_create_call_word": pc,
                    "descriptor_load_word": load_pc,
                    "child_descriptor_word": child,
                })

    pair_counts = Counter(
        (r["parent_descriptor_word"], r["child_descriptor_word"])
        for r in rows
    )

    report = {
        "method": "intra-method CFG + nearby constant descriptor at object-create call",
        "descriptor_count": len(descriptors),
        "distinct_method_entrypoints": len(starts),
        "resolved_creation_rows": len(rows),
        "unique_parent_child_edges": len(pair_counts),
        "unresolved_dynamic_create_sites": unresolved,
        "parent_child_edges": [
            {
                "parent_descriptor_word": p,
                "child_descriptor_word": c,
                "static_sites": n,
            }
            for (p, c), n in pair_counts.most_common()
        ],
        "creation_rows": rows,
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

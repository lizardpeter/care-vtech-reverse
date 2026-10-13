#!/usr/bin/env python3
"""Build a deterministic, ROM-backed original-function work queue for Care Bears.

BTB-style source reconstruction requires a bounded evidence packet for every
known executable entry, not just a call-target census. This script joins:

* direct far-call targets reached by the conservative µ'nSP CFG;
* constructor, destructor and event-handler entries from all 95 descriptors;
* bootstrap roots that need not appear as direct call targets.

It emits one index and bounded JSON shards containing *actual original*
instruction bytes, CFG successors, direct calls and opaque transfer stops.
It does NOT emit dummy C++, invent pseudocode, or claim that an entry is
behaviorally reconstructed. Later Ghidra exports can be joined by entry_word.

Usage:
  python tools/build_function_packets.py "....LOW.bin" --out build/care-functions
"""
from __future__ import annotations

import argparse
import hashlib
import json
from collections import Counter, deque
from pathlib import Path

from class_descriptors import scan_descriptors, words_from
from unsp_cfg import decode_control, decode_switch_targets, walk

EXPECTED_LOW_SHA1 = "a27f105fe32c3bfeb0ac4d745faafe1a12859045"
ROOTS = (0x8009, 0x8056, 0x2B9A5)
CODE_LO, CODE_HI = 0x8000, 0x2BC00


def owner_index(descriptors: list[dict]) -> dict[int, list[dict]]:
    owners: dict[int, list[dict]] = {}

    def register(target: int | None, descriptor: int, role: str, event: int | None):
        if target is None:
            return
        owners.setdefault(target, []).append({
            "descriptor_word": descriptor,
            "role": role,
            "event_id": event,
        })

    for d in descriptors:
        ident = d["descriptor_word"]
        register(d["constructor_target_word"], ident, "constructor", None)
        register(d["destructor_target_word"], ident, "destructor", None)
        for h in d["handlers"]:
            if not h.get("null"):
                register(h["target_word"], ident, "event_handler", h["event_id"])
    return owners


def function_packet(
    words: list[int],
    entry: int,
    entry_set: set[int],
    ownership: dict[int, list[dict]],
    max_instructions: int,
) -> dict:
    todo = deque([entry])
    visited: set[int] = set()
    calls: list[dict] = []
    branches: list[dict] = []
    stops: Counter[str] = Counter()
    truncated = False

    while todo:
        pc = todo.popleft()
        while CODE_LO <= pc < CODE_HI and pc < len(words) and pc not in visited:
            if pc != entry and pc in entry_set:
                stops["other_known_function_entry"] += 1
                break
            if len(visited) >= max_instructions:
                truncated = True
                stops["instruction_cap"] += 1
                todo.clear()
                break
            targets = decode_switch_targets(words, pc, CODE_LO, CODE_HI)
            if targets is not None:
                visited.add(pc)
                for target in targets:
                    branches.append({"at": pc, "to": target, "kind": "switch"})
                    todo.append(target)
                stops["switch"] += 1
                break
            ins = decode_control(words, pc)
            if not ins.valid or pc + ins.words > len(words):
                stops[ins.kind if not ins.valid else "truncated_instruction"] += 1
                break
            visited.add(pc)

            if ins.kind == "call":
                calls.append({"at": pc, "to": ins.target})
                pc += ins.words
                continue
            if ins.kind == "goto":
                branches.append({"at": pc, "to": ins.target, "kind": "goto"})
                if ins.target is not None:
                    todo.append(ins.target)
                break
            if ins.kind == "indirect_goto":
                stops["unresolved_indirect_transfer"] += 1
                break
            if ins.kind.startswith("j"):
                branches.append({"at": pc, "to": ins.target, "kind": ins.kind})
                if ins.target is not None:
                    todo.append(ins.target)
                if ins.kind == "jmp":
                    break
                pc += ins.words
                continue
            if ins.kind in ("retf", "reti"):
                stops[ins.kind] += 1
                break
            pc += ins.words
        else:
            if not (CODE_LO <= pc < CODE_HI):
                stops["outside_classified_code"] += 1

    instruction_rows = []
    digest = hashlib.sha256()
    for pc in sorted(visited):
        ins = decode_control(words, pc)
        encoded_words = words[pc:pc + ins.words]
        instruction_rows.append({"word": pc, "raw": encoded_words, "kind": ins.kind})
        digest.update(pc.to_bytes(4, "little"))
        for word in encoded_words:
            digest.update(word.to_bytes(2, "little"))

    return {
        "entry_word": entry,
        "entry_byte": entry * 2,
        "class_owners": ownership.get(entry, []),
        "instruction_count": len(instruction_rows),
        "sha256_addressed_instructions": digest.hexdigest(),
        "calls": calls,
        "branches": branches,
        "stops": dict(stops),
        "truncated": truncated,
        "instructions": instruction_rows,
        "verification": {
            "cpu_instruction_evidence": True,
            "ghidra_pseudocode_available": None,
            "cpp_body_complete": None,
            "cpp_linked": None,
            "retail_behavior_verified": None,
        },
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("low_rom", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--shard-size", type=int, default=48)
    parser.add_argument("--max-instructions", type=int, default=8192)
    parser.add_argument("--allow-unverified-rom", action="store_true")
    args = parser.parse_args()

    if args.shard_size < 1 or args.max_instructions < 1:
        parser.error("--shard-size and --max-instructions must be positive")

    data = args.low_rom.read_bytes()
    sha1 = hashlib.sha1(data).hexdigest()
    if sha1 != EXPECTED_LOW_SHA1 and not args.allow_unverified_rom:
        parser.error(f"Expected verified LOW SHA1 {EXPECTED_LOW_SHA1}; got {sha1}")
    words = words_from(data)
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, CODE_LO, CODE_HI
    )
    ownership = owner_index(descriptors)
    method_entries = set(ownership)
    initial = sorted(set(ROOTS) | method_entries)
    reachability = walk(words, initial)
    entries = sorted({
        *initial,
        *(t for t in reachability["targets"] if CODE_LO <= t < CODE_HI),
    })
    entry_set = set(entries)

    args.out.mkdir(parents=True, exist_ok=True)
    index_rows = []
    shard_paths = []
    totals = Counter()
    for shard_index, offset in enumerate(range(0, len(entries), args.shard_size)):
        packets = [
            function_packet(
                words, entry, entry_set, ownership, args.max_instructions
            )
            for entry in entries[offset:offset + args.shard_size]
        ]
        for packet in packets:
            totals["instructions_across_packets"] += packet["instruction_count"]
            totals["direct_calls_across_packets"] += len(packet["calls"])
            totals["truncated_packets"] += int(packet["truncated"])
            totals["unresolved_indirect_stops"] += packet["stops"].get(
                "unresolved_indirect_transfer", 0
            )
            index_rows.append({
                "entry_word": packet["entry_word"],
                "entry_byte": packet["entry_byte"],
                "class_owner_count": len(packet["class_owners"]),
                "instruction_count": packet["instruction_count"],
                "sha256_addressed_instructions":
                    packet["sha256_addressed_instructions"],
                "truncated": packet["truncated"],
                "shard": shard_index,
            })

        filename = f"shard-{shard_index:03d}.json"
        (args.out / filename).write_text(
            json.dumps({"functions": packets}, separators=(",", ":")) + "\n",
            encoding="utf-8",
        )
        shard_paths.append(filename)

    manifest = {
        "schema": "care-retail-function-evidence-v1",
        "low_sha1": sha1,
        "descriptor_count": len(descriptors),
        "class_method_entrypoints": len(method_entries),
        "direct_or_bootstrap_reachable_entrypoints": len(entries),
        "conservative_cfg_instruction_starts": reachability["instruction_starts"],
        "totals": dict(totals),
        "shards": shard_paths,
        "index": index_rows,
        "caution": (
            "Function packets are ROM instruction evidence, not complete "
            "Ghidra decompilation or verified C++ function implementations. "
            "Computed jumps and shared-tail function boundaries remain "
            "conservative/unresolved."
        ),
    }
    (args.out / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(json.dumps({key: value for key, value in manifest.items()
                      if key not in ("index", "shards")}, indent=2))


if __name__ == "__main__":
    main()

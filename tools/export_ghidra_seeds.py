#!/usr/bin/env python3
"""Produce complete candidate-function seeds for headless Ghidra µ'nSP analysis.

Use the verified, privately supplied LOW ROM; neither ROM bytes nor the
original binary are written to the output directory. Entries are evidence
candidates, NOT a claim that Ghidra has decompiled or validated them.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
from collections import defaultdict
from pathlib import Path

from class_descriptors import scan_descriptors, words_from
from unsp_cfg import walk

KNOWN_SHA1 = "a27f105fe32c3bfeb0ac4d745faafe1a12859045"
ROOTS = {
    0x8009: "cartridge_init_candidate",
    0x8056: "cartridge_init_alternate",
    0x2B9A5: "game_bootstrap",
    0xAFEC: "cart_reset_vector",
}
CODE_LOW, CODE_HIGH = 0x8000, 0x2BC00


def collect(data: bytes) -> tuple[dict, list[dict]]:
    sha = hashlib.sha1(data).hexdigest()
    if sha != KNOWN_SHA1:
        raise ValueError(f"Unknown LOW ROM SHA-1 {sha}; expected {KNOWN_SHA1}")

    words = words_from(data)
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, CODE_LOW, CODE_HIGH
    )
    entries: dict[int, set[str]] = defaultdict(set)
    for addr, role in ROOTS.items():
        entries[addr].add(role)

    for d in descriptors:
        cls = d["descriptor_word"]
        entries[d["constructor_target_word"]].add(f"class_{cls:04X}_ctor")
        entries[d["destructor_target_word"]].add(f"class_{cls:04X}_dtor")
        for h in d["handlers"]:
            if not h.get("null") and h["target_word"] is not None:
                entries[h["target_word"]].add(
                    f"class_{cls:04X}_event_{h['event_id']:04X}"
                )

    class_methods = set(entries)
    cfg = walk(words, sorted(class_methods), max_linear=12000)
    for target in cfg["targets"]:
        if CODE_LOW <= target < CODE_HIGH:
            entries[target].add("reachable_direct_call")

    # Scan classification not based on raw opcode sequence. This distinguishes
    # a reachable function candidate from a false call-shaped data word.
    rows = [
        {
            "word": address,
            "byte": address * 2,
            "roles": sorted(roles),
            "known_class_method": address in class_methods,
        }
        for address, roles in sorted(entries.items())
    ]
    summary = {
        "schema": "care-ghidra-function-seeds-v1",
        "rom_sha1": sha,
        "descriptor_count": len(descriptors),
        "known_class_or_bootstrap_entries": len(class_methods),
        "all_candidate_entries": len(rows),
        "reachable_cfg_instruction_starts": cfg["instruction_starts"],
        "reachable_cfg_stops": cfg["stops"],
        "warning": (
            "This is a conservative Ghidra entrypoint queue, not original "
            "source, Ghidra pseudocode, or a verified complete function census."
        ),
    }
    return summary, rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("low_rom", type=Path)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()

    summary, rows = collect(args.low_rom.read_bytes())
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "manifest.json").write_text(
        json.dumps(summary, indent=2) + "\n", encoding="utf-8"
    )
    (args.out / "entries.txt").write_text(
        "".join(f"0x{r['word']:06X}\n" for r in rows), encoding="ascii"
    )
    with (args.out / "entries.csv").open("w", newline="", encoding="utf-8") as fh:
        writer = csv.writer(fh)
        writer.writerow(("word", "byte", "known_class_method", "roles"))
        writer.writerows((
            f"0x{r['word']:06X}", f"0x{r['byte']:06X}",
            int(r["known_class_method"]), ";".join(r["roles"])
        ) for r in rows)
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()

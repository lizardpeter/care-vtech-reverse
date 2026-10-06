#!/usr/bin/env python3
"""Focused completion/rating evidence probe for all nine activities.

Known completion paths converge on:
  0x295B9  result-category mapper
  0x295EC  common post-game transition
  0x29614  Adventure completion persistence/interstitial helper

This probe finds activity controller methods/secondary entrypoints that reach
those helpers, then emits exact CFG instructions, memory accesses, immediates,
call edges, and event sends. It is designed to recover the remaining live
progress counters and rating formulas without naming fields from proximity.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from activity_state_map import (
    ACTIVITIES,
    all_method_starts,
    descriptor_map,
    direct_mem,
    method_report,
    walk_method,
)
from class_descriptors import immediate16_load, words_from
from unsp_cfg import decode_control

RATING_HELPER = 0x295B9
POST_GAME_HELPER = 0x295EC
ADVENTURE_COMPLETION_HELPER = 0x29614
FOCUS_TARGETS = {
    RATING_HELPER: "rating_helper",
    POST_GAME_HELPER: "post_game_transition",
    ADVENTURE_COMPLETION_HELPER: "adventure_completion_persistence",
}

KNOWN_RATING_CALLERS = (0x13F50, 0x184E0, 0x1942B, 0x22884)


def raw_method_evidence(
    words: list[int],
    start: int,
    method_starts: set[int],
) -> dict:
    pcs = walk_method(words, start, method_starts)
    instructions = []
    memory = []
    immediates = []
    focus_calls = []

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
            memory.append({"pc_word": pc, **mem})

        imm = immediate16_load(words, pc)
        if imm is not None:
            immediates.append({"pc_word": pc, "value": imm})

        if ins.kind == "call" and ins.target in FOCUS_TARGETS:
            focus_calls.append({
                "call_word": pc,
                "target_word": ins.target,
                "target_role": FOCUS_TARGETS[ins.target],
                "context_start_word": max(0, pc - 20),
                "context_words": words[max(0, pc - 20):pc + 2],
            })

    return {
        "entry_word": start,
        "instruction_starts": len(pcs),
        "instructions": instructions,
        "memory_sites": memory,
        "immediate16_values": immediates,
        "focus_calls": focus_calls,
    }


def activity_methods(words, descs, method_starts, descriptor_ids):
    rows = []
    for activity, meta in ACTIVITIES.items():
        for descriptor_word in meta["classes"]:
            desc = descs.get(descriptor_word)
            if desc is None:
                continue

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
                summary = method_report(
                    words, start, method_starts, descriptor_ids
                )
                raw = raw_method_evidence(words, start, method_starts)
                if raw["focus_calls"]:
                    rows.append({
                        "activity": activity,
                        "descriptor_word": descriptor_word,
                        "method_role": role,
                        "source_event_id": event_id,
                        "method_word": start,
                        "summary": summary,
                        "raw_evidence": raw,
                    })

        for start in meta.get("secondary_entrypoints", []):
            summary = method_report(
                words, start, method_starts, descriptor_ids
            )
            raw = raw_method_evidence(words, start, method_starts)
            if raw["focus_calls"]:
                rows.append({
                    "activity": activity,
                    "descriptor_word": None,
                    "method_role": "secondary_entrypoint",
                    "source_event_id": None,
                    "method_word": start,
                    "summary": summary,
                    "raw_evidence": raw,
                })
    return rows


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    descriptor_ids = set(descs)
    method_starts = all_method_starts(descs)

    direct_activity_paths = activity_methods(
        words, descs, method_starts, descriptor_ids
    )

    rating_callers = []
    for start in KNOWN_RATING_CALLERS:
        rating_callers.append({
            "function_word": start,
            "raw_evidence": raw_method_evidence(
                words, start, method_starts
            ),
            "summary": method_report(
                words, start, method_starts, descriptor_ids
            ),
        })

    report = {
        "focus_helpers": [
            {"word": word, "role": role}
            for word, role in FOCUS_TARGETS.items()
        ],
        "known_rating_callers": rating_callers,
        "activity_paths_reaching_focus_helpers": direct_activity_paths,
        "proof_goal": (
            "Recover activity-specific live progress and performance formulas "
            "only from direct memory/register flow into the common completion "
            "and rating helpers. Preserve unknown fields numerically until the "
            "comparison/math is explicit."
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

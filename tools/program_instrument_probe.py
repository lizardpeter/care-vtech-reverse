#!/usr/bin/env python3
"""Prove or falsify the candidate SunMidi program -> instrument remap.

The candidate table is 14 u16 values at LOW byte 0x1017D8:
    1,2,4,7,8,9,15,21,22,24,27,28,29,31

That correlation is strong because the SunMidi corpus uses program selectors
0..13 and every candidate is a valid index into the 35-object instrument bank,
but it is not promoted to a proven runtime mapping until code reaches it.

This probe follows the direct-call CFG rooted at sequence playback 0x1C7D1 and
reports every reference pattern to logical word address 0x080BEC, its segment
and offset components, plus nearby uses of the 14 candidate values.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter
from pathlib import Path

from class_descriptors import immediate16_load, words_from
from unsp_cfg import decode_control, walk

PROGRAM_TABLE_LOW_BYTE = 0x1017D8
PROGRAM_TABLE_WORD = PROGRAM_TABLE_LOW_BYTE // 2
PROGRAM_TABLE_SEGMENT = PROGRAM_TABLE_WORD >> 16
PROGRAM_TABLE_OFFSET = PROGRAM_TABLE_WORD & 0xFFFF
PROGRAM_COUNT = 14
SEQUENCE_PLAYBACK_WORD = 0x1C7D1

EXPECTED_VALUES = [1, 2, 4, 7, 8, 9, 15, 21, 22, 24, 27, 28, 29, 31]


def raw_pair_hits(words: list[int], first: int, second: int) -> list[int]:
    return [
        i for i in range(len(words) - 1)
        if words[i] == first and words[i + 1] == second
    ]


def immediate_hits(words: list[int], pcs: set[int], value: int) -> list[int]:
    return sorted(pc for pc in pcs if immediate16_load(words, pc) == value)


def paired_address_materializations(
    words: list[int],
    pcs: set[int],
    segment_hits: list[int],
    offset_hits: list[int],
    radius: int = 24,
) -> list[dict]:
    pc_set = set(pcs)
    rows = []
    for segment_pc in segment_hits:
        for offset_pc in offset_hits:
            if abs(segment_pc - offset_pc) > radius:
                continue

            lo = max(0, min(segment_pc, offset_pc) - radius)
            hi = min(len(words), max(segment_pc, offset_pc) + radius + 1)
            reachable_window = sorted(pc for pc in pc_set if lo <= pc < hi)
            control = []
            for pc in reachable_window:
                ins = decode_control(words, pc)
                if ins.kind != "normal":
                    control.append({
                        "pc_word": pc,
                        "kind": ins.kind,
                        "target_word": ins.target,
                        "raw_words": words[pc:pc + ins.words],
                    })

            rows.append({
                "segment_load_word": segment_pc,
                "offset_load_word": offset_pc,
                "distance_words": abs(segment_pc - offset_pc),
                "window_start_word": lo,
                "window_end_word_exclusive": hi,
                "reachable_instruction_words": reachable_window,
                "raw_words": words[lo:hi],
                "control_flow_in_window": control,
            })
    return rows


def contexts(words: list[int], hits: list[int], radius: int = 8) -> list[dict]:
    rows = []
    for pc in hits:
        lo = max(0, pc - radius)
        hi = min(len(words), pc + radius + 1)
        rows.append({
            "center_word": pc,
            "start_word": lo,
            "end_word_exclusive": hi,
            "words": words[lo:hi],
        })
    return rows


def direct_calls_from_seen(words: list[int], pcs: set[int]) -> list[dict]:
    out = []
    for pc in sorted(pcs):
        ins = decode_control(words, pc)
        if ins.kind == "call" and ins.target is not None:
            out.append({"call_word": pc, "target_word": ins.target})
    return out


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("low", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    data = args.low.read_bytes()
    words = words_from(data)

    byte_end = PROGRAM_TABLE_LOW_BYTE + PROGRAM_COUNT * 2
    if byte_end > len(data):
        raise SystemExit("LOW image is too small for candidate program table")

    actual_values = [
        int.from_bytes(
            data[PROGRAM_TABLE_LOW_BYTE + i * 2:
                 PROGRAM_TABLE_LOW_BYTE + i * 2 + 2],
            "little",
        )
        for i in range(PROGRAM_COUNT)
    ]

    cfg = walk(words, [SEQUENCE_PLAYBACK_WORD], include_instruction_words=True)
    seeds = cfg["targets"]
    expanded = walk(words, seeds, include_instruction_words=True)
    seen = set(cfg["instruction_words"]) | set(expanded["instruction_words"])

    segment_hits = immediate_hits(words, seen, PROGRAM_TABLE_SEGMENT)
    offset_hits = immediate_hits(words, seen, PROGRAM_TABLE_OFFSET)

    # Raw far-pointer representations can also be stored as data or synthesized
    # outside immediate-load encodings.
    far_pair_segment_offset = raw_pair_hits(
        words, PROGRAM_TABLE_SEGMENT, PROGRAM_TABLE_OFFSET
    )
    far_pair_offset_segment = raw_pair_hits(
        words, PROGRAM_TABLE_OFFSET, PROGRAM_TABLE_SEGMENT
    )

    paired_materializations = paired_address_materializations(
        words,
        seen,
        segment_hits,
        offset_hits,
    )

    candidate_value_refs = Counter()
    for pc in seen:
        imm = immediate16_load(words, pc)
        if imm in EXPECTED_VALUES:
            candidate_value_refs[imm] += 1

    report = {
        "candidate_table": {
            "low_byte_offset": PROGRAM_TABLE_LOW_BYTE,
            "logical_word_address": PROGRAM_TABLE_WORD,
            "segment": PROGRAM_TABLE_SEGMENT,
            "offset_word": PROGRAM_TABLE_OFFSET,
            "count": PROGRAM_COUNT,
            "expected_values": EXPECTED_VALUES,
            "actual_values": actual_values,
            "matches_expected": actual_values == EXPECTED_VALUES,
        },
        "sequence_playback_root_word": SEQUENCE_PLAYBACK_WORD,
        "playback_cfg": cfg,
        "expanded_cfg": {
            "seed_count": len(seeds),
            "instruction_starts": expanded["instruction_starts"],
            "function_or_call_targets": expanded["function_or_call_targets"],
            "stops": expanded["stops"],
        },
        "candidate_table_references": {
            "segment_immediate_hits_in_reachable_graph": segment_hits,
            "offset_immediate_hits_in_reachable_graph": offset_hits,
            "segment_hit_contexts": contexts(words, segment_hits),
            "offset_hit_contexts": contexts(words, offset_hits),
            "raw_segment_offset_pairs_global": far_pair_segment_offset,
            "raw_offset_segment_pairs_global": far_pair_offset_segment,
            "paired_reachable_materializations": paired_materializations,
        },
        "candidate_value_immediates_in_reachable_graph": [
            {"value": value, "refs": refs}
            for value, refs in sorted(candidate_value_refs.items())
        ],
        "direct_calls_from_reachable_points": direct_calls_from_seen(words, seen),
        "proof_rule": (
            "Do not promote the table to a runtime program->instrument remap "
            "unless the sequence playback graph reaches a code/data reference "
            "to 0x080BEC or an equivalent bounded lookup can be proven. A "
            "segment/offset pair is stronger than either immediate in isolation."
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

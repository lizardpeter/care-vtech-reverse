#!/usr/bin/env python3
"""Focused proof probe for palette descriptor word order.

Retail graphics init stores:
  [0x0015] = DS=0x3F:[0xFFC2]  (palette descriptor table offset)
  [0x0016] = DS=0x3F:[0xFFC3]  (palette descriptor table segment)

Functions 0x1A10F and 0x1A127 then select a two-word descriptor by palette ID
and pass the resulting far source to block transfer 0x00BF93. The exact order
of the two words inside each selected descriptor is intentionally unresolved.

This probe emits the full focused CFG/instruction evidence needed to prove
which selected descriptor word becomes source offset vs source segment.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from activity_state_map import direct_mem
from class_descriptors import immediate16_load, words_from
from unsp_cfg import decode_control, walk

FULL_PALETTE = 0x1A10F
BANK_PALETTE = 0x1A127
BLOCK_TRANSFER = 0x00BF93
PALETTE_OFFSET_GLOBAL = 0x0015
PALETTE_SEGMENT_GLOBAL = 0x0016


def method_evidence(words: list[int], entry: int) -> dict:
    cfg = walk(words, [entry], include_instruction_words=True)
    pcs = cfg.get("instruction_words", [])

    instructions = []
    memory_sites = []
    immediates = []
    block_transfer_calls = []

    for pc in pcs:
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
            memory_sites.append({
                "pc_word": pc,
                **mem,
            })

        imm = immediate16_load(words, pc)
        if imm is not None:
            immediates.append({
                "pc_word": pc,
                "value": imm,
            })

        if ins.kind == "call" and ins.target == BLOCK_TRANSFER:
            block_transfer_calls.append({
                "call_word": pc,
                "context_start_word": max(0, pc - 20),
                "context_words": words[max(0, pc - 20):pc + 2],
            })

    return {
        "entry_word": entry,
        "instruction_starts": cfg["instruction_starts"],
        "instructions": instructions,
        "memory_sites": memory_sites,
        "immediates": immediates,
        "block_transfer_calls": block_transfer_calls,
        "palette_root_global_refs": [
            row for row in memory_sites
            if row.get("address") in {
                PALETTE_OFFSET_GLOBAL,
                PALETTE_SEGMENT_GLOBAL,
            }
        ],
    }


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())

    report = {
        "full_palette_function_word": FULL_PALETTE,
        "bank_palette_function_word": BANK_PALETTE,
        "block_transfer_function_word": BLOCK_TRANSFER,
        "palette_descriptor_offset_global": PALETTE_OFFSET_GLOBAL,
        "palette_descriptor_segment_global": PALETTE_SEGMENT_GLOBAL,
        "full_palette": method_evidence(words, FULL_PALETTE),
        "bank_palette": method_evidence(words, BANK_PALETTE),
        "proof_goal": (
            "Trace the two selected descriptor words through register/stack "
            "flow into 0x00BF93 and assign offset/segment polarity only when "
            "that mapping is direct. Do not infer polarity from numeric range."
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

#!/usr/bin/env python3
"""Decode B4D4 menu/navigation configuration blocks from the mode registry.

For every runtime mode whose primary spawn list constructs descriptor B4D4,
the constructor args form a far pointer to a menu config:

  +0 style/state
  +1 help/instruction event
  +2 Learning Zone shortcut target mode (or FFFF)
  +3 Exit/back target mode (or FFFF)
  +4 choice count
  +5... choice records, 6 words each

Choice records end in a far pointer to a compact target-selection list.

The first word is a candidate-count N.  When N > 0, the following N words are
runtime-mode candidates; the menu handler chooses one using the runtime
remainder helper.  N=1 is therefore a deterministic transition.  N=0 enters
mode-specific special handling rather than naming an action opcode.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from class_descriptors import words_from
from mode_registry import MODE_COUNT, MODE_RECORD_WORDS, MODE_TABLE, far, parse_spawn_list

MENU_DESCRIPTOR = 0xB4D4

def decode_action(words: list[int], ptr: int, max_targets: int = 32) -> dict:
    if not (0 <= ptr < len(words)):
        return {"pointer_word": ptr, "error": "outside_rom"}

    count = words[ptr]
    out = {"pointer_word": ptr, "selector_count": count}
    if count == 0:
        out["semantic"] = "mode-specific special handling"
        out["targets"] = []
        out["raw_words"] = words[ptr:ptr + 8]
        return out

    if count > max_targets or ptr + 1 + count > len(words):
        out["semantic"] = "invalid_or_truncated_target_list"
        out["error"] = "implausible_or_truncated_count"
        out["raw_words"] = words[ptr:ptr + 8]
        return out

    targets = words[ptr + 1:ptr + 1 + count]
    out["targets"] = targets
    out["semantic"] = (
        "deterministic runtime-mode transition"
        if count == 1
        else "runtime-selected mode family"
    )
    out["raw_words"] = words[ptr:ptr + 1 + count]
    return out

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW ROM or logical cartridge image")
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    menus = []

    # class_descriptors scan bounds are unnecessary here: mode spawn lists are
    # already proven.  Parse only enough to identify B4D4 and its far config.
    dummy_descriptors = {MENU_DESCRIPTOR}
    for index in range(MODE_COUNT):
        p = MODE_TABLE + index * MODE_RECORD_WORDS
        rec = words[p:p + MODE_RECORD_WORDS]
        mode_id = rec[0]
        spawn_start = far(rec[1], rec[2])

        # parse_spawn_list normally validates against a descriptor set.  B4D4
        # menus each contain exactly one spawn record, so parse directly.
        if not (0 <= spawn_start + 2 < len(words)):
            continue
        if words[spawn_start] != MENU_DESCRIPTOR:
            continue

        seg, off = words[spawn_start + 1], words[spawn_start + 2]
        cfg = far(seg, off)
        if not (0 <= cfg + 4 < len(words)):
            continue

        header = words[cfg:cfg + 5]
        count = header[4]
        choices = []
        q = cfg + 5
        for choice_index in range(count):
            row = words[q:q + 6]
            if len(row) < 6:
                break
            action_ptr = far(row[4], row[5])
            choices.append({
                "choice_index": choice_index,
                "fields": row[:4],
                "action_pointer_word": action_ptr,
                "action": decode_action(words, action_ptr),
            })
            q += 6

        menus.append({
            "mode_id": mode_id,
            "mode_table_index": index,
            "config_word": cfg,
            "style_state": header[0],
            "help_event": header[1],
            "learning_zone_target": None if header[2] == 0xFFFF else header[2],
            "exit_back_target": None if header[3] == 0xFFFF else header[3],
            "choice_count": count,
            "choices": choices,
        })

    report = {
        "menu_descriptor": MENU_DESCRIPTOR,
        "menu_count": len(menus),
        "menus": menus,
    }
    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Validate and report the hidden Care Bears audio/sound-test mode.

This scanner intentionally checks code/data invariants from the verified LOW
ROM rather than depending on extracted assets:

- B4D4 hidden event 0x2108 -> runtime mode 0x25 from main-menu mode 0x1D;
- hidden input mask/state around 0x24A1C;
- B6E1 test row bounds;
- BED2 19-entry visible selector index mapping.

It does not attempt to emulate the low-level joystick gesture.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from class_descriptors import words_from

def require(words: list[int], addr: int, expected: list[int], label: str) -> None:
    actual = words[addr:addr + len(expected)]
    if actual != expected:
        raise SystemExit(
            f"{label} signature mismatch at {addr:#x}: "
            f"expected {[hex(x) for x in expected]}, "
            f"got {[hex(x) for x in actual]}"
        )

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="verified LOW ROM")
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())

    # Hidden input gate: [0x21E1] & 0x0520 == 0x0520.
    require(words, 0x24A22, [0x9311, 0x21E1, 0xB309, 0x0520, 0x4309, 0x0520],
            "hidden input gate")
    # Event 0x2108, argument 2.
    require(words, 0x24A80, [0x990C, 0x2108, 0x9642], "hidden event emission")

    # B6E1 ctor constants.  These encode current/min/max values for 3 rows.
    require(words, 0x2352B, [0x6309, 0x8000], "row0 base")
    require(words, 0x23538, [0x9309, 0x2000], "row1 base")
    require(words, 0x23545, [0x6309, 0x4000], "row2 base")
    # Maxima are materialized directly/through negated-immediate forms:
    # -0x7FE6 = 0x801A and -0x3FE1 = 0xC01F.
    require(words, 0x23531, [0x690C, 0x7FE6], "row0 maximum")
    require(words, 0x2353E, [0x950A, 0x218C], "row1 maximum")
    require(words, 0x2354A, [0x690C, 0x3FE1], "row2 maximum")

    rows = [
        {"row": 0, "start": 0x8000, "end": 0x801A, "count": 0x1B,
         "service": 0x1C7D1, "role": "music sequence audition"},
        {"row": 1, "start": 0x2000, "end": 0x218C, "count": 0x18D,
         "service": 0x258EA, "role": "event/effect namespace"},
        {"row": 2, "start": 0xC000, "end": 0xC01F, "count": 0x20,
         "service": 0x258EA, "role": "alternate audio/effect namespace"},
    ]

    # BED2 constructor dispatches resource IDs 0x046E..0x0480 to indices 0..18.
    require(words, 0x2ABFC, [0x9403, 0x030A, 0xFB92, 0x4252],
            "BED2 selector dispatch")

    report = {
        "mode": 0x25,
        "role": "hidden audio/sound test",
        "entry": {
            "source_mode": 0x1D,
            "event_id": 0x2108,
            "input_gate_word": 0x24A22,
            "input_global": 0x21E1,
            "input_mask": 0x0520,
            "neutral_base": 0x0500,
            "direction_bit": 0x0020,
            "direction_semantic": "Down",
            "event_emit_word": 0x24A80,
            "event_argument": 2,
        },
        "controller_descriptor": 0xB6E1,
        "controller_constructor": 0x2350D,
        "confirm_handler": 0x235C3,
        "navigation_handler": 0x2360A,
        "back_handler": 0x236BB,
        "rows": rows,
        "music_sequence_count_matches_row0": rows[0]["count"] == 27,
        "visible_selector": {
            "descriptor": 0xBED2,
            "constructor": 0x2AB72,
            "resource_id_start": 0x046E,
            "resource_id_end": 0x0480,
            "index_start": 0,
            "index_end": 18,
            "count": 19,
        },
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()

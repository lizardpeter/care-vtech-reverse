#!/usr/bin/env python3
"""Exact-ROM evidence guards for selected linked Care Bears native routines.

This verifies the known LOW chip and the original opcode/immediate landmarks
and class-handler pointer associations. It is NOT a behavioral equivalence
check; the corresponding C++ is exercised by CTest separately.
"""
from __future__ import annotations

import argparse
import hashlib
import struct
from pathlib import Path

EXPECTED_SHA1 = "a27f105fe32c3bfeb0ac4d745faafe1a12859045"

# Each interval is [first word, end word), bounded at known entrypoints.
LANDMARKS = {
    "1A107_word_fill": (0x1A107, 0x1A10F, (0x9290, 0x9A90)),
    "1A10F_full_palette": (0x1A10F, 0x1A127, (0x2B00, 0x0100)),
    "1A127_bank_palette": (0x1A127, 0x1A145, (0x2B00, 0xBF93)),
    "1A388_palette_transparency": (0x1A388, 0x1A396, (0x2B00, 0x8000)),
    "1A396_palette_write": (0x1A396, 0x1A3A4, (0x2B00,)),
    "1A3A4_disable_page1": (0x1A3A4, 0x1A3B5, (0x2813, 0xFFF7)),
    "1A3B5_disable_page2": (0x1A3B5, 0x1A3C6, (0x2819, 0xFFF7)),
    "1A3D0_page2_priority": (0x1A3D0, 0x1A3DF, (0x2818, 0x3000, 0xCFFF)),
    "1A3DF_page1_priority": (0x1A3DF, 0x1A3EE, (0x2812, 0x3000, 0xCFFF)),
    "25C9F_video_irq": (0x25C9F, 0x25D20, (0x2862, 0xFFF8, 0x2863)),
}

EVENT_HANDLERS = {
    "BAB8_audio_released": (0xBAB8, 0x0103, 0x27E98),
    "BAB8_configure": (0xBAB8, 0x201E, 0x27F77),
    "B8E1_feedback_ready": (0xB8E1, 0x2010, 0x232BD),
}


def validate(low_data: bytes) -> dict:
    digest = hashlib.sha1(low_data).hexdigest()
    if digest != EXPECTED_SHA1:
        raise ValueError(f"LOW ROM SHA-1 mismatch: {digest}")
    words = struct.unpack(f"<{len(low_data) // 2}H", low_data)
    for name, (start, end, literals) in LANDMARKS.items():
        interval = words[start:end]
        for literal in literals:
            if literal not in interval:
                raise AssertionError(f"{name}: missing {literal:#06x}")

    for name, (descriptor, event_id, expected_handler) in EVENT_HANDLERS.items():
        count = words[descriptor + 1]
        matches = []
        for i in range(count):
            actual_event = words[descriptor + 4 + 2 * i]
            slot = words[descriptor + 5 + 2 * i]
            if actual_event == event_id and slot:
                matches.append((words[slot] << 16) | words[slot + 1])
        if matches != [expected_handler]:
            raise AssertionError(f"{name}: handler mismatch: {matches!r}")

    return {
        "rom_sha1": digest,
        "landmark_checks": len(LANDMARKS),
        "descriptor_handler_checks": len(EVENT_HANDLERS),
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("low_rom", type=Path)
    args = parser.parse_args()
    print(validate(args.low_rom.read_bytes()))


if __name__ == "__main__":
    main()

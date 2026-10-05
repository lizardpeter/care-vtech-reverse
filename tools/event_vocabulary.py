#!/usr/bin/env python3
"""Recover and validate the Care Bears runtime event vocabulary.

The class descriptors provide the receiver side of the protocol.  A handful of
engine/input call sites provide enough independent evidence to assign semantic
names to the shared lifecycle and controller events below.

Unknown gameplay-specific 0x20xx events remain numeric by design.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from class_descriptors import immediate16_load, scan_descriptors, words_from

EVENT_DISPATCH_CALL = (0xF041, 0xC278)

KNOWN = {
    0x0001: {
        "name": "update_tick",
        "confidence": "high",
        "meaning": "regular runtime/gameplay update or service tick",
    },
    0x0100: {
        "name": "mode_resources_loaded",
        "confidence": "proven",
        "meaning": "root-only notification emitted after new-mode resource/video setup; root finalizes then broadcasts mode-enter",
    },
    0x0101: {
        "name": "pre_unload_release",
        "confidence": "high",
        "meaning": "pre-unload cleanup; handlers release/destroy owned runtime objects",
    },
    0x0102: {
        "name": "mode_objects_unloaded",
        "confidence": "proven",
        "meaning": "root-only notification emitted immediately after bulk current-mode object teardown",
    },
    0x0103: {
        "name": "audio_slot_released",
        "confidence": "high",
        "meaning": "audio cue/slot completed or was forcibly released; subscribers advance queued audio/game state",
    },
    0x2003: {
        "name": "request_mode_transition",
        "confidence": "proven",
        "meaning": "root-only request carrying a target runtime mode plus transition-control payload",
    },
    0x2014: {
        "name": "activate",
        "confidence": "high",
        "meaning": "activate/enable an object or controller",
    },
    0x2015: {
        "name": "deactivate",
        "confidence": "high",
        "meaning": "deactivate/disable an object or controller",
    },
    0x201A: {
        "name": "mode_enter",
        "confidence": "high",
        "meaning": "mode/object entry initialization after mode objects are constructed",
    },
    0x2101: {
        "name": "ok_confirm",
        "confidence": "proven",
        "meaning": "V.Smile OK button / confirm",
    },
    0x2102: {
        "name": "quit_back",
        "confidence": "proven",
        "meaning": "V.Smile Quit button / back",
    },
    0x2103: {
        "name": "help",
        "confidence": "proven",
        "meaning": "V.Smile Help button",
    },
    0x2104: {
        "name": "abc_learning_zone",
        "confidence": "proven",
        "meaning": "V.Smile ABC button; used by Care Bears as Learning Zone shortcut",
    },
    0x2105: {
        "name": "directional_input",
        "confidence": "proven",
        "meaning": "joystick/directional movement with encoded direction bits",
    },
    0x2107: {
        "name": "input_release",
        "confidence": "high",
        "meaning": "combined controller state returned to neutral / input released",
    },
    0x2108: {
        "name": "hidden_test_gesture",
        "confidence": "proven",
        "meaning": "hidden gesture/test event; only B4D4 handles it, entering sound test",
    },
}

def require(words: list[int], addr: int, expected: list[int], label: str) -> None:
    actual = words[addr:addr + len(expected)]
    if actual != expected:
        raise SystemExit(
            f"{label} signature mismatch at {addr:#x}: "
            f"expected {[hex(x) for x in expected]}, got {[hex(x) for x in actual]}"
        )


def direct_dispatch_calls(words: list[int]) -> list[int]:
    """Return direct calls to the shared event dispatcher at 0x1C278."""
    first, second = EVENT_DISPATCH_CALL
    return [
        pc
        for pc in range(len(words) - 1)
        if words[pc] == first and words[pc + 1] == second
    ]


def nearest_event_load(
    words: list[int],
    call_word: int,
    candidate_events: set[int],
    back_words: int = 20,
) -> tuple[int, int] | None:
    """Find the closest preceding immediate load of a known receiver event ID.

    The dispatcher ABI is still being reconstructed, so this is deliberately
    evidence-oriented rather than register-assignment-oriented: only IDs that
    exist in the recovered receiver vocabulary are accepted.
    """
    hits: list[tuple[int, int]] = []
    for pc in range(max(0, call_word - back_words), call_word):
        event_id = immediate16_load(words, pc)
        if event_id in candidate_events:
            hits.append((pc, event_id))
    return hits[-1] if hits else None

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="verified LOW ROM")
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    words = words_from(args.rom.read_bytes())
    descriptors = scan_descriptors(
        words, 0xB000, 0xC000, 0xB000, 0xD000, 0x8000, 0x2BC00
    )

    counts = Counter()
    receivers: dict[int, list[dict]] = {}
    for d in descriptors:
        for h in d["handlers"]:
            if h.get("null"):
                continue
            event = h["event_id"]
            counts[event] += 1
            receivers.setdefault(event, []).append({
                "descriptor_word": d["descriptor_word"],
                "handler_word": h["target_word"],
            })

    # Low-level controller decoder: internal button values 1..4 map directly
    # to the four standard V.Smile buttons.
    require(words, 0x24B10, [0x990C, 0x2101], "OK event")
    require(words, 0x24B14, [0x990C, 0x2102], "Quit event")
    require(words, 0x24B18, [0x990C, 0x2103], "Help event")
    require(words, 0x24B1C, [0x990C, 0x2104], "ABC event")

    # Directional and release events.
    require(words, 0x24B63, [0x990C, 0x2105], "directional event")
    require(words, 0x24AA4, [0x990C, 0x2107], "input release event")
    require(words, 0x24A80, [0x990C, 0x2108, 0x9642], "hidden test event")

    # Resource/video load completion reaches the root through 0x0100.
    require(words, 0x0C7FE, [0x990C, 0x0100, 0xD8C8, 0xF041, 0xC278],
            "mode resources loaded event")

    # Resource shutdown broadcasts 0x0101 immediately before the bulk object
    # teardown service, then emits the root-only 0x0102 callback.
    require(words, 0x0C96A, [0x990C, 0x0101], "pre-unload event")
    require(words, 0x0C96D, [0xF041, 0xC278], "pre-unload dispatcher")
    require(words, 0x0C96F, [0xF042, 0x12BB], "bulk object teardown")
    require(words, 0x0C975, [0x990C, 0x0102], "post-unload root event")

    # Audio slot service / release path: natural completion and forced teardown
    # converge on event 0x0103.
    require(words, 0x0F4BA, [0x9309, 0x0103, 0xD2C8, 0xF041, 0xC278],
            "audio-slot release broadcast")
    require(words, 0x0F53D, [0xF042, 0x6E30, 0x9309, 0x0103, 0xD2C8],
            "forced audio-slot release event")

    # 0x2003 is the root-only runtime-mode transition request.  Common
    # completion flow selects mode 0x24 or 0x1E and sends it through 0x2003.
    require(words, 0x29603, [0x925E, 0x950A, 0x0804], "post-game transition payload")
    require(words, 0x2960C, [0x9309, 0x2003, 0xD2C8, 0xF041, 0xC278],
            "mode-transition request broadcast")

    # Root mode entry broadcasts 0x201A after constructing all mode objects.
    require(words, 0x25018, [0x9309, 0x201A], "mode-enter event")
    require(words, 0x2501B, [0xF041, 0xC278], "mode-enter dispatcher")

    candidate_events = set(counts) | set(KNOWN)
    senders: dict[int, list[dict]] = defaultdict(list)
    for call_word in direct_dispatch_calls(words):
        match = nearest_event_load(words, call_word, candidate_events)
        if match is None:
            continue
        load_word, event_id = match
        senders[event_id].append({
            "call_word": call_word,
            "load_word": load_word,
        })

    known_rows = []
    for event, meta in sorted(KNOWN.items()):
        event_senders = senders.get(event, [])
        known_rows.append({
            "event_id": event,
            **meta,
            "receiver_classes": counts.get(event, 0),
            "receivers": receivers.get(event, []),
            "direct_send_sites": len(event_senders),
            "senders": event_senders,
        })

    report = {
        "descriptor_count": len(descriptors),
        "known_events": known_rows,
        "unresolved_events": [
            {
                "event_id": event,
                "receiver_classes": count,
                "receivers": receivers[event],
                "direct_send_sites": len(senders.get(event, [])),
                "senders": senders.get(event, []),
            }
            for event, count in sorted(
                counts.items(), key=lambda kv: (-kv[1], kv[0])
            )
            if event not in KNOWN
        ],
        "sender_scan": {
            "dispatcher_word": 0x1C278,
            "direct_dispatch_calls": len(direct_dispatch_calls(words)),
            "method": "nearest preceding immediate load restricted to recovered receiver event IDs",
            "back_words": 20,
        },
        "reserved_or_absent_standard_input_event": {
            "event_id": 0x2106,
            "receiver_classes": counts.get(0x2106, 0),
            "note": "no validated class descriptor handles 0x2106",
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

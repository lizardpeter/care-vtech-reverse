#!/usr/bin/env python3
"""Correlate gameplay event senders and receivers by retail activity.

This is aimed at unresolved 0x20xx messages such as 0x2004/0x2010.  It combines
validated class descriptors with conservative per-method CFG walks and records
exact immediate-load + dispatcher call sites for each sender.

No semantic names are assigned here.  The output is evidence for naming later.
"""
from __future__ import annotations

import argparse
import json
from collections import defaultdict
from pathlib import Path

from activity_state_map import (
    ACTIVITIES,
    all_method_starts,
    descriptor_map,
    method_report,
)
from class_descriptors import words_from


def activity_descriptor_map() -> dict[int, list[str]]:
    out: dict[int, list[str]] = defaultdict(list)
    for activity, meta in ACTIVITIES.items():
        for descriptor in meta["classes"]:
            out[descriptor].append(activity)
    return dict(out)


def wanted_event(event_id: int, selected: set[int]) -> bool:
    if selected:
        return event_id in selected
    return 0x2000 <= event_id <= 0x20FF


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path)
    ap.add_argument(
        "--event",
        type=lambda value: int(value, 0),
        action="append",
        default=[],
        help="restrict to an event ID; repeatable (example: --event 0x2004)",
    )
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    selected = set(args.event)
    words = words_from(args.rom.read_bytes())
    descs = descriptor_map(words)
    descriptor_ids = set(descs)
    method_starts = all_method_starts(descs)
    descriptor_activities = activity_descriptor_map()

    events: dict[int, dict] = {}

    def row(event_id: int) -> dict:
        return events.setdefault(event_id, {
            "event_id": event_id,
            "senders": [],
            "receivers": [],
        })

    # Receiver side: every validated descriptor, annotated with activity
    # ownership when the descriptor is one of the known activity controllers.
    for descriptor_word, desc in descs.items():
        activities = descriptor_activities.get(descriptor_word, [])
        for handler in desc["handlers"]:
            if handler.get("null"):
                continue
            event_id = handler["event_id"]
            if not wanted_event(event_id, selected):
                continue
            row(event_id)["receivers"].append({
                "descriptor_word": descriptor_word,
                "handler_word": handler["target_word"],
                "activities": activities,
            })

    # Sender side: walk every known activity controller method plus the
    # activity-specific secondary entrypoints.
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

            for role, source_event_id, method_word in methods:
                report = method_report(words, method_word, method_starts, descriptor_ids)
                for send in report["event_sends"]:
                    event_id = send["event_id"]
                    if not wanted_event(event_id, selected):
                        continue
                    row(event_id)["senders"].append({
                        "activity": activity,
                        "descriptor_word": descriptor_word,
                        "method_role": role,
                        "source_handler_event": source_event_id,
                        "method_word": method_word,
                        "event_load_word": send["load_word"],
                        "dispatch_word": send["dispatch_word"],
                    })

        for entrypoint in meta.get("secondary_entrypoints", []):
            report = method_report(words, entrypoint, method_starts, descriptor_ids)
            for send in report["event_sends"]:
                event_id = send["event_id"]
                if not wanted_event(event_id, selected):
                    continue
                row(event_id)["senders"].append({
                    "activity": activity,
                    "descriptor_word": None,
                    "method_role": "secondary_entrypoint",
                    "source_handler_event": None,
                    "method_word": entrypoint,
                    "event_load_word": send["load_word"],
                    "dispatch_word": send["dispatch_word"],
                })

    event_rows = []
    for event_id in sorted(events):
        info = events[event_id]
        sender_activities = sorted({s["activity"] for s in info["senders"]})
        receiver_activities = sorted({
            activity
            for receiver in info["receivers"]
            for activity in receiver["activities"]
        })
        same_activity = sorted(set(sender_activities) & set(receiver_activities))
        event_rows.append({
            **info,
            "sender_count": len(info["senders"]),
            "receiver_count": len(info["receivers"]),
            "sender_activities": sender_activities,
            "receiver_activities": receiver_activities,
            "same_activity_sender_receiver": same_activity,
        })

    event_rows.sort(
        key=lambda item: (
            -len(item["same_activity_sender_receiver"]),
            -item["sender_count"],
            -item["receiver_count"],
            item["event_id"],
        )
    )

    report = {
        "method": (
            "validated activity descriptors + conservative method CFG + exact "
            "event immediate-load/dispatcher send sites"
        ),
        "selected_events": sorted(selected),
        "events": event_rows,
    }

    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")


if __name__ == "__main__":
    main()

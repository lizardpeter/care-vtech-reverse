#!/usr/bin/env python3
"""Extract and structurally parse Care Bears' 27 SunMidi/SunMidiAr streams."""
from __future__ import annotations
import argparse
import json
import struct
from collections import Counter
from pathlib import Path

TABLE_OFFSET = 0x1012B6
SEQUENCE_COUNT = 27
VOICE_COUNT = 298
TOTAL_POINTERS = SEQUENCE_COUNT + VOICE_COUNT
HIGH_LOGICAL_BYTE_BASE = 0x400000
HIGH_WORD_BASE = HIGH_LOGICAL_BYTE_BASE // 2

def read_ptrs(low: bytes) -> list[int]:
    end = TABLE_OFFSET + TOTAL_POINTERS * 4
    if end > len(low):
        raise ValueError("LOW image is too small for the known sequence/voice table")
    return [struct.unpack_from("<I", low, TABLE_OFFSET + i * 4)[0] for i in range(TOTAL_POINTERS)]

def high_offset(word_address: int) -> int:
    return (word_address - HIGH_WORD_BASE) * 2

def parse_events(data: bytes) -> dict:
    pos = 0
    counts = Counter()
    programs = Counter()
    channels = Counter()
    note_values = Counter()
    volumes = Counter()
    dt_values = Counter()
    note_families = Counter()
    tempos = Counter()
    durations = Counter()
    unknown_words = Counter()

    while pos + 2 <= len(data):
        word = struct.unpack_from("<H", data, pos)[0]
        hi = word >> 8
        lo = word & 0xFF

        # 0x00PP..0x0FPP: program change. High byte is channel,
        # low byte is program/instrument selector.
        if hi <= 0x0F:
            counts["program"] += 1
            channels[hi] += 1
            programs[lo] += 1
            pos += 2
            continue

        # 0x10XY YYYY: pitch/extended command, two 16-bit words.
        if hi == 0x10 and pos + 4 <= len(data):
            counts["pitch_or_extended"] += 1
            pos += 4
            continue

        if word == 0x2000:
            counts["end"] += 1
            pos += 2
            break

        # Public SunMidi notes describe tempo as 0x2XYY with X >= 8.
        if 0x28 <= hi <= 0x2F:
            counts["tempo"] += 1
            tempos[word] += 1
            pos += 2
            continue

        # 0x40DD: hold/duration value.
        if hi == 0x40:
            counts["duration"] += 1
            durations[lo] += 1
            pos += 2
            continue

        # 0x8..0xF note family, three words total:
        #   first word: family / DT-like field / channel
        #   second word: upper byte still unknown, low byte = note
        #   third word: upper byte still unknown, low byte = volume
        if 0x80 <= hi <= 0xFF and pos + 6 <= len(data):
            word2 = struct.unpack_from("<H", data, pos + 2)[0]
            word3 = struct.unpack_from("<H", data, pos + 4)[0]
            channel = word & 0x000F
            dt = (word >> 4) & 0x00FF
            family = word >> 12
            note = word2 & 0x00FF
            volume = word3 & 0x00FF

            counts["note"] += 1
            channels[channel] += 1
            note_families[family] += 1
            dt_values[dt] += 1
            note_values[note] += 1
            volumes[volume] += 1
            pos += 6
            continue

        counts["unknown"] += 1
        unknown_words[word] += 1
        pos += 2

    return {
        "event_counts": dict(counts),
        "program_values": {str(k): v for k, v in sorted(programs.items())},
        "observed_channels": {str(k): v for k, v in sorted(channels.items())},
        "note_values": {str(k): v for k, v in sorted(note_values.items())},
        "volume_values": {str(k): v for k, v in sorted(volumes.items())},
        "dt_values": {str(k): v for k, v in sorted(dt_values.items())},
        "note_families": {str(k): v for k, v in sorted(note_families.items())},
        "tempo_words": {f"0x{k:04X}": v for k, v in sorted(tempos.items())},
        "duration_values": {str(k): v for k, v in sorted(durations.items())},
        "unknown_words": {f"0x{k:04X}": v for k, v in sorted(unknown_words.items())},
        "parsed_bytes": pos,
        "fully_parsed": pos == len(data) and counts.get("unknown", 0) == 0,
        "terminates_with_0x2000": data.endswith(b"\x00\x20"),
    }

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("low", type=Path)
    ap.add_argument("high", type=Path)
    ap.add_argument("--out", type=Path, help="write 27 .sunmidi files")
    ap.add_argument("--json", type=Path)
    args = ap.parse_args()

    low = args.low.read_bytes()
    high = args.high.read_bytes()
    ptrs = read_ptrs(low)
    if ptrs != sorted(ptrs):
        raise SystemExit("known sequence/voice table is not monotonic; wrong revision or profile")

    rows = []
    aggregate = Counter()
    aggregate_programs = Counter()
    aggregate_channels = Counter()

    for i in range(SEQUENCE_COUNT):
        start, end = high_offset(ptrs[i]), high_offset(ptrs[i + 1])
        if not (0 <= start < end <= len(high)):
            raise SystemExit(f"sequence {i} points outside HIGH: {start:#x}..{end:#x}")

        payload = high[start:end]
        parsed = parse_events(payload)
        aggregate.update(parsed["event_counts"])
        aggregate_programs.update({int(k): v for k, v in parsed["program_values"].items()})
        aggregate_channels.update({int(k): v for k, v in parsed["observed_channels"].items()})
        row = {
            "id": i,
            "pointer_word": ptrs[i],
            "high_offset": start,
            "end_high_offset": end,
            "size": len(payload),
            **parsed,
        }
        rows.append(row)

        if args.out:
            args.out.mkdir(parents=True, exist_ok=True)
            args.out.joinpath(f"sequence_{i:02d}_{start:06x}.sunmidi").write_bytes(payload)

    report = {
        "table_offset_low": TABLE_OFFSET,
        "sequence_count": SEQUENCE_COUNT,
        "voice_count_after_sequences": VOICE_COUNT,
        "aggregate_event_counts": dict(aggregate),
        "aggregate_program_values": {str(k): v for k, v in sorted(aggregate_programs.items())},
        "aggregate_channels": {str(k): v for k, v in sorted(aggregate_channels.items())},
        "all_fully_parsed": all(r["fully_parsed"] for r in rows),
        "all_have_end_marker": all(r["terminates_with_0x2000"] for r in rows),
        "sequences": rows,
    }

    text = json.dumps(report, indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(text + "\n", encoding="utf-8")

    print(json.dumps({
        "sequence_count": len(rows),
        "aggregate_event_counts": dict(aggregate),
        "all_fully_parsed": report["all_fully_parsed"],
        "all_have_end_marker": report["all_have_end_marker"],
    }, indent=2))

if __name__ == "__main__":
    main()

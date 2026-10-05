#!/usr/bin/env python3
"""Extract Care Bears' 27 SunMidi/SunMidiAr sequences from the retail pointer table."""
from __future__ import annotations
import argparse
import json
import struct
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
    counts = {"program":0,"pitch_or_extended":0,"tempo":0,"duration":0,"note":0,"end":0,"unknown":0}
    programs, channels = set(), set()
    while pos + 2 <= len(data):
        lo, cmd = data[pos], data[pos + 1]
        if cmd <= 0x0F:
            counts["program"] += 1; programs.add(lo); channels.add(cmd); pos += 2
        elif cmd == 0x10:
            counts["pitch_or_extended"] += 1; pos += 4
        elif cmd == 0x20 and lo == 0:
            counts["end"] += 1; pos += 2; break
        elif 0x27 <= cmd <= 0x2E:
            counts["tempo"] += 1; pos += 2
        elif cmd == 0x40:
            counts["duration"] += 1; pos += 2
        elif 0x80 <= cmd <= 0x8F and pos + 6 <= len(data):
            counts["note"] += 1; channels.add((lo >> 4) & 0xF); pos += 6
        else:
            counts["unknown"] += 1; pos += 2
    return {
        "event_counts": counts, "program_values": sorted(programs),
        "observed_channels": sorted(channels), "parsed_bytes": pos,
        "terminates_with_0x2000": data.endswith(b"\x00\x20"),
    }

def main() -> None:
    ap=argparse.ArgumentParser()
    ap.add_argument("low",type=Path); ap.add_argument("high",type=Path)
    ap.add_argument("--out",type=Path,help="write 27 .sunmidi files")
    ap.add_argument("--json",type=Path)
    args=ap.parse_args(); low=args.low.read_bytes(); high=args.high.read_bytes(); ptrs=read_ptrs(low)
    if ptrs != sorted(ptrs):
        raise SystemExit("known sequence/voice table is not monotonic; wrong revision or profile")
    rows=[]
    for i in range(SEQUENCE_COUNT):
        start,end=high_offset(ptrs[i]),high_offset(ptrs[i+1])
        if not (0 <= start < end <= len(high)):
            raise SystemExit(f"sequence {i} points outside HIGH: {start:#x}..{end:#x}")
        payload=high[start:end]
        row={"id":i,"pointer_word":ptrs[i],"high_offset":start,"end_high_offset":end,
             "size":len(payload),**parse_events(payload)}
        rows.append(row)
        if args.out:
            args.out.mkdir(parents=True,exist_ok=True)
            args.out.joinpath(f"sequence_{i:02d}_{start:06x}.sunmidi").write_bytes(payload)
    report={"table_offset_low":TABLE_OFFSET,"sequence_count":SEQUENCE_COUNT,
            "voice_count_after_sequences":VOICE_COUNT,"sequences":rows}
    text=json.dumps(report,indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True,exist_ok=True); args.json.write_text(text+"\n",encoding="utf-8")
    print(json.dumps({"sequence_count":len(rows),
                      "all_have_end_marker":all(r["terminates_with_0x2000"] for r in rows)},indent=2))

if __name__=="__main__":
    main()

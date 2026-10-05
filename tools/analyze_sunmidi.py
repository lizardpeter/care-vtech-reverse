#!/usr/bin/env python3
"""Parse Care Bears' SunMidi/SunMidiAr sequences without unknown opcodes."""
from __future__ import annotations

import argparse
import json
import struct
from collections import Counter, defaultdict
from pathlib import Path

TABLE_OFFSET=0x1012B6
SEQUENCE_COUNT=27
VOICE_COUNT=298
HIGH_WORD_BASE=0x200000

GM_PERCUSSION={
    36:"Bass Drum 1",37:"Side Stick",38:"Acoustic Snare",40:"Electric Snare",
    41:"Low Floor Tom",42:"Closed Hi-Hat",43:"High Floor Tom",45:"Low Tom",
    46:"Open Hi-Hat",47:"Low-Mid Tom",48:"Hi-Mid Tom",49:"Crash Cymbal 1",
    54:"Tambourine",57:"Crash Cymbal 2",59:"Ride Cymbal 2",81:"Open Triangle",
}

def high_offset(word_address:int)->int:
    return (word_address-HIGH_WORD_BASE)*2

def read_sequences(low:bytes,high:bytes)->list[tuple[int,int,bytes]]:
    count=SEQUENCE_COUNT+VOICE_COUNT
    ptrs=[struct.unpack_from("<I",low,TABLE_OFFSET+4*i)[0] for i in range(count)]
    if ptrs!=sorted(ptrs):
        raise ValueError("sequence/voice table is not monotonic")
    rows=[]
    for i in range(SEQUENCE_COUNT):
        start=high_offset(ptrs[i])
        end=high_offset(ptrs[i+1])
        if not (0<=start<end<=len(high)):
            raise ValueError(f"sequence {i} outside HIGH: {start:#x}..{end:#x}")
        rows.append((start,end,high[start:end]))
    return rows

def parse_sequence(payload:bytes)->dict:
    pos=0
    events=[]
    unknown=[]
    while pos<len(payload):
        if pos+2>len(payload):
            unknown.append({"offset":pos,"reason":"truncated word"})
            break
        lo,hi=payload[pos],payload[pos+1]
        word=lo|(hi<<8)

        if hi<=0x0f:
            events.append({
                "type":"program_change","offset":pos,
                "channel":hi,"program":lo,"word":word,
            })
            pos+=2
        elif hi==0x10:
            if pos+4>len(payload):
                unknown.append({"offset":pos,"reason":"truncated 0x10 event"})
                break
            word1=struct.unpack_from("<H",payload,pos+2)[0]
            events.append({
                "type":"extended_0x10","offset":pos,
                "word0":word,"word1":word1,
            })
            pos+=4
        elif hi==0x20 and lo==0:
            events.append({"type":"end","offset":pos,"word":word})
            pos+=2
            break
        elif 0x28<=hi<=0x2f:
            events.append({
                "type":"tempo","offset":pos,
                "opcode":hi,"value":lo,"word":word,
            })
            pos+=2
        elif hi==0x40:
            events.append({
                "type":"duration","offset":pos,
                "value":lo,"word":word,
            })
            pos+=2
        elif hi>=0x80:
            if pos+6>len(payload):
                unknown.append({"offset":pos,"reason":"truncated note"})
                break
            word1,word2=struct.unpack_from("<HH",payload,pos+2)
            events.append({
                "type":"note","offset":pos,
                "class_nibble":(word>>12)&0xf,
                "dt":(word>>4)&0xff,
                "channel":word&0xf,
                "note_or_sample":word1&0xff,
                "parameter_1":(word1>>8)&0xff,
                "volume":word2&0xff,
                "parameter_2":(word2>>8)&0xff,
                "words":[word,word1,word2],
            })
            pos+=6
        else:
            unknown.append({
                "offset":pos,"reason":"unclassified opcode","word":word,
            })
            pos+=2

    return {
        "events":events,
        "unknown":unknown,
        "parsed_bytes":pos,
        "complete":pos==len(payload) and not unknown,
        "terminates_with_0x2000":payload.endswith(b"\x00\x20"),
    }

def percussion_candidates(high:bytes)->list[dict]:
    sig=b"Sunplus Tech.02."
    offsets=[]; at=0
    while True:
        at=high.find(sig,at)
        if at<0: break
        offsets.append(at); at+=1
    result=[]
    for iid,off in enumerate(offsets):
        rate,size,u1,u2,u3,u4=struct.unpack_from("<6I",high,off+0x10)
        flag=u3&0xff
        keys=[(u3>>8)&0xff,(u3>>16)&0xff,(u3>>24)&0xff]
        if flag==0x05 and u1==u2 and keys[0]==keys[1]==keys[2]:
            result.append({
                "instrument_id":iid,
                "encoded_key":keys[0],
                "gm_percussion_name":GM_PERCUSSION.get(keys[0]),
                "high_offset":off,
            })
    return result

def main()->None:
    ap=argparse.ArgumentParser()
    ap.add_argument("low",type=Path)
    ap.add_argument("high",type=Path)
    ap.add_argument("--json",type=Path)
    args=ap.parse_args()
    low=args.low.read_bytes(); high=args.high.read_bytes()

    sequences=read_sequences(low,high)
    parsed=[]
    aggregate=Counter()
    note_channels=Counter()
    note_classes=Counter()
    program_values=Counter()
    program_channels=Counter()
    percussion_indices=Counter()

    for sid,(start,end,payload) in enumerate(sequences):
        p=parse_sequence(payload)
        counts=Counter(e["type"] for e in p["events"])
        aggregate.update(counts)
        for e in p["events"]:
            if e["type"]=="note":
                note_channels[e["channel"]]+=1
                note_classes[e["class_nibble"]]+=1
                if e["channel"]==9:
                    percussion_indices[e["note_or_sample"]]+=1
            elif e["type"]=="program_change":
                program_values[e["program"]]+=1
                program_channels[e["channel"]]+=1
        parsed.append({
            "id":sid,
            "high_start":start,
            "high_start_hex":f"0x{start:06x}",
            "high_end":end,
            "high_end_hex":f"0x{end:06x}",
            "bytes":len(payload),
            "event_counts":dict(counts),
            "unknown_count":len(p["unknown"]),
            "complete":p["complete"],
            "terminates_with_0x2000":p["terminates_with_0x2000"],
        })

    drums=percussion_candidates(high)
    drum_map=[]
    if len(drums)==16 and sorted(percussion_indices)==list(range(16)):
        for index,item in enumerate(drums):
            drum_map.append({
                "sequence_sample_index":index,
                "instrument_id":item["instrument_id"],
                "encoded_key":item["encoded_key"],
                "gm_percussion_name":item["gm_percussion_name"],
                "note_event_count":percussion_indices[index],
                "high_offset_hex":f"0x{item['high_offset']:06x}",
            })

    report={
        "sequence_count":len(parsed),
        "total_sequence_bytes":sum(x["bytes"] for x in parsed),
        "aggregate_event_counts":dict(aggregate),
        "all_streams_parse_without_unknown_opcodes":all(x["unknown_count"]==0 for x in parsed),
        "all_streams_end_exactly_at_0x2000":all(x["terminates_with_0x2000"] for x in parsed),
        "note_channels":dict(sorted(note_channels.items())),
        "note_class_nibbles":{f"0x{k:x}":v for k,v in sorted(note_classes.items())},
        "program_values":dict(sorted(program_values.items())),
        "program_channels":dict(sorted(program_channels.items())),
        "channel_9_sample_indices":dict(sorted(percussion_indices.items())),
        "channel_9_percussion_mapping":{
            "confidence":"strong structural match; runtime xref confirmation still pending",
            "all_indices_0_through_15_observed":sorted(percussion_indices)==list(range(16)),
            "mapping":drum_map,
        },
        "sequences":parsed,
    }

    if not report["all_streams_parse_without_unknown_opcodes"]:
        raise SystemExit("sequence parser left unknown opcodes")
    if not report["all_streams_end_exactly_at_0x2000"]:
        raise SystemExit("one or more sequences do not terminate exactly at 0x2000")

    text=json.dumps(report,indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True,exist_ok=True)
        args.json.write_text(text+"\n",encoding="utf-8")
    print(json.dumps({k:v for k,v in report.items() if k!="sequences"},indent=2))

if __name__=="__main__":
    main()

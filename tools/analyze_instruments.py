#!/usr/bin/env python3
"""Analyze the 35 Sunplus Tech.02. instrument/sample objects in Care Bears."""
from __future__ import annotations

import argparse
import json
import struct
from collections import Counter
from pathlib import Path

SIG=b"Sunplus Tech.02."
HEADER_SIZE=0x28

GM_PERCUSSION={
    35:"Acoustic Bass Drum",36:"Bass Drum 1",37:"Side Stick",
    38:"Acoustic Snare",39:"Hand Clap",40:"Electric Snare",
    41:"Low Floor Tom",42:"Closed Hi-Hat",43:"High Floor Tom",
    44:"Pedal Hi-Hat",45:"Low Tom",46:"Open Hi-Hat",
    47:"Low-Mid Tom",48:"Hi-Mid Tom",49:"Crash Cymbal 1",
    50:"High Tom",51:"Ride Cymbal 1",52:"Chinese Cymbal",
    53:"Ride Bell",54:"Tambourine",55:"Splash Cymbal",56:"Cowbell",
    57:"Crash Cymbal 2",58:"Vibraslap",59:"Ride Cymbal 2",
    60:"Hi Bongo",61:"Low Bongo",62:"Mute Hi Conga",63:"Open Hi Conga",
    64:"Low Conga",65:"High Timbale",66:"Low Timbale",67:"High Agogo",
    68:"Low Agogo",69:"Cabasa",70:"Maracas",71:"Short Whistle",
    72:"Long Whistle",73:"Short Guiro",74:"Long Guiro",75:"Claves",
    76:"Hi Wood Block",77:"Low Wood Block",78:"Mute Cuica",
    79:"Open Cuica",80:"Mute Triangle",81:"Open Triangle",
}

def occurrences(data:bytes,needle:bytes)->list[int]:
    out=[]; pos=0
    while True:
        pos=data.find(needle,pos)
        if pos<0: return out
        out.append(pos); pos+=1

def analyze(data:bytes)->dict:
    offsets=occurrences(data,SIG)
    rows=[]
    for idx,off in enumerate(offsets):
        if off+HEADER_SIZE>len(data):
            raise ValueError(f"truncated instrument header at 0x{off:X}")
        rate,size,u1,u2,u3,u4=struct.unpack_from("<6I",data,off+0x10)
        flag=u3&0xff
        key0=(u3>>8)&0xff
        key1=(u3>>16)&0xff
        key2=(u3>>24)&0xff

        # u2 is an exact word-count end marker for this title.  The payload
        # begins at +0x28; odd declared byte counts are rounded down to the
        # physical 16-bit storage boundary.
        physical_end=off+u2*2
        payload_start=off+HEADER_SIZE
        payload_size=physical_end-payload_start
        expected_payload=size-(size&1)

        if physical_end>len(data) or payload_size<0:
            raise ValueError(f"instrument {idx}: invalid u2 boundary")
        if payload_size!=expected_payload:
            raise ValueError(
                f"instrument {idx}: payload invariant failed "
                f"({payload_size} != {expected_payload})"
            )
        if not (HEADER_SIZE//2 <= u1 <= u2):
            raise ValueError(f"instrument {idx}: invalid u1/u2 ordering")

        loop_start=off+u1*2
        one_shot=(u1==u2)
        repeated_key=(key0==key1==key2)
        row={
            "id":idx,
            "high_offset":off,
            "high_offset_hex":f"0x{off:06x}",
            "sample_rate":rate,
            "declared_size":size,
            "physical_payload_bytes":payload_size,
            "physical_end":physical_end,
            "physical_end_hex":f"0x{physical_end:06x}",
            "u1_word_offset":u1,
            "u2_word_offset":u2,
            "candidate_loop_start":loop_start,
            "candidate_loop_start_hex":f"0x{loop_start:06x}",
            "candidate_loop_bytes":(u2-u1)*2,
            "flag":flag,
            "flag_hex":f"0x{flag:02x}",
            "key_bytes":[key0,key1,key2],
            "one_shot_candidate":one_shot,
            "repeated_key":repeated_key,
        }
        if one_shot and flag==0x05 and repeated_key:
            row["percussion_candidate"]=True
            row["percussion_key"]=key0
            row["gm_percussion_name"]=GM_PERCUSSION.get(key0)
        else:
            row["percussion_candidate"]=False
        rows.append(row)

    percussion=[r for r in rows if r["percussion_candidate"]]
    return {
        "instrument_count":len(rows),
        "flag_counts":{
            f"0x{k:02x}":v for k,v in sorted(Counter(r["flag"] for r in rows).items())
        },
        "payload_boundary_invariant_all":all(
            r["physical_payload_bytes"]==r["declared_size"]-(r["declared_size"]&1)
            for r in rows
        ),
        "looped_candidate_count":sum(not r["one_shot_candidate"] for r in rows),
        "one_shot_candidate_count":sum(r["one_shot_candidate"] for r in rows),
        "percussion_candidate_count":len(percussion),
        "percussion_candidates":[
            {
                "sample_index":i,
                "instrument_id":r["id"],
                "encoded_key":r["percussion_key"],
                "gm_percussion_name":r["gm_percussion_name"],
                "high_offset_hex":r["high_offset_hex"],
            }
            for i,r in enumerate(percussion)
        ],
        "objects":rows,
    }

def main()->None:
    ap=argparse.ArgumentParser()
    ap.add_argument("high",type=Path,help="known-good 2 MiB HIGH chip")
    ap.add_argument("--json",type=Path)
    args=ap.parse_args()
    report=analyze(args.high.read_bytes())
    if report["instrument_count"]!=35:
        raise SystemExit(f"expected 35 instruments, found {report['instrument_count']}")
    if report["percussion_candidate_count"]!=16:
        raise SystemExit(
            f"expected 16 one-shot percussion candidates, "
            f"found {report['percussion_candidate_count']}"
        )
    text=json.dumps(report,indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True,exist_ok=True)
        args.json.write_text(text+"\n",encoding="utf-8")
    print(json.dumps({k:v for k,v in report.items() if k!="objects"},indent=2))

if __name__=="__main__":
    main()

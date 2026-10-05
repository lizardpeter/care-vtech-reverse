#!/usr/bin/env python3
"""Resolve Care Bears' ROM-resident SunPlus audio pointer tables."""
from __future__ import annotations
import argparse
import json
import struct
from pathlib import Path

SEQ_VOICE_TABLE = 0x1012B6
SEQUENCE_COUNT = 27
VOICE_COUNT = 298
INSTRUMENT_TABLE_START = 0x101832
INSTRUMENT_TABLE_END = 0x1018EE
HIGH_WORD_BASE = 0x200000

def occurrences(data: bytes, sig: bytes) -> list[int]:
    out=[]; at=0
    while True:
        at=data.find(sig,at)
        if at<0: return out
        out.append(at); at+=1

def target_high_offset(word_address: int) -> int:
    return (word_address-HIGH_WORD_BASE)*2

def main() -> None:
    ap=argparse.ArgumentParser()
    ap.add_argument("low",type=Path); ap.add_argument("high",type=Path); ap.add_argument("--json",type=Path)
    args=ap.parse_args(); low,high=args.low.read_bytes(),args.high.read_bytes()
    voice_headers=occurrences(high,b"SunplusTech.02.")
    instrument_headers=occurrences(high,b"Sunplus Tech.02.")
    tone=high.find(b"SP_ToneMaker")
    table=[struct.unpack_from("<I",low,SEQ_VOICE_TABLE+4*i)[0] for i in range(SEQUENCE_COUNT+VOICE_COUNT)]
    seq_ptrs=table[:SEQUENCE_COUNT]; voice_ptrs=table[SEQUENCE_COUNT:]
    resolved_voices=[target_high_offset(x) for x in voice_ptrs]
    instrument_entries=[]; metadata_words=[]; i=INSTRUMENT_TABLE_START
    while i<INSTRUMENT_TABLE_END:
        word=struct.unpack_from("<H",low,i)[0]
        if 0x20<=word<=0x2F and i+4<=INSTRUMENT_TABLE_END:
            offset_word=struct.unpack_from("<H",low,i+2)[0]
            target=(word<<16)|offset_word; hoff=target_high_offset(target)
            if hoff==tone:
                kind,index="tone_maker",None
            elif hoff in instrument_headers:
                kind,index="instrument",instrument_headers.index(hoff)
            else:
                kind,index="unknown_pointer",None
            instrument_entries.append({
                "table_offset":i,"segment":word,"offset_word":offset_word,
                "pointer_word":target,"high_offset":hoff,"kind":kind,"instrument_index":index,
            }); i+=4
        else:
            metadata_words.append({"table_offset":i,"value":word}); i+=2
    report={
        "sequence_voice_table":{
            "low_offset":SEQ_VOICE_TABLE,"sequence_count":SEQUENCE_COUNT,"voice_count":VOICE_COUNT,
            "sequence_high_offsets":[target_high_offset(x) for x in seq_ptrs],
            "voice_high_offsets":resolved_voices,
            "voice_table_matches_all_headers":resolved_voices==voice_headers,
        },
        "instrument_table":{
            "low_start":INSTRUMENT_TABLE_START,"low_end":INSTRUMENT_TABLE_END,
            "instrument_header_count":len(instrument_headers),"tone_maker_high_offset":tone,
            "entries":instrument_entries,"metadata_words":metadata_words,
            "all_instrument_headers_resolved":sorted(e["high_offset"] for e in instrument_entries if e["kind"]=="instrument")==instrument_headers,
        },
    }
    text=json.dumps(report,indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True,exist_ok=True); args.json.write_text(text+"\n",encoding="utf-8")
    print(json.dumps({
        "voice_table_matches_all_headers":report["sequence_voice_table"]["voice_table_matches_all_headers"],
        "instrument_entries":sum(e["kind"]=="instrument" for e in instrument_entries),
        "tone_maker_entries":sum(e["kind"]=="tone_maker" for e in instrument_entries),
        "all_instrument_headers_resolved":report["instrument_table"]["all_instrument_headers_resolved"],
    },indent=2))

if __name__=="__main__":
    main()

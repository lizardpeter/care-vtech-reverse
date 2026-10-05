#!/usr/bin/env python3
"""Walk µ'nSP instruction boundaries and index direct far calls/gotos.

This is intentionally a control-flow scanner, not a full disassembler. It uses only
instruction-length and direct-control-transfer encoding facts needed for xref seeding.
ROM words are read little-endian.
"""
from __future__ import annotations
import argparse
import json
from collections import Counter
from pathlib import Path

DEFAULT_RANGES=[(0x010000,0x011000),(0x014000,0x01F000),(0x020000,0x02E000),(0x030000,0x057800)]

def u16le(data: bytes, off: int) -> int:
    return data[off] | (data[off+1]<<8)

def instruction_words(op: int) -> int:
    op0=op>>12; op1=(op>>6)&7; opn=(op>>3)&7
    return 2 if ((op0<14 and op1==4 and opn in (1,2,3)) or (op0==15 and op1 in (1,2))) else 1

def direct_target(op: int, next_word: int) -> tuple[str,int] | None:
    if (op & 0xFFC0)==0xF040:
        return "call",((op&0x3F)<<16)|next_word
    if (op & 0xFFC0)==0xFE80:
        return "goto",((op&0x3F)<<16)|next_word
    return None

def parse_range(s: str) -> tuple[int,int]:
    a,b=s.split(":",1); return int(a,0),int(b,0)

def main() -> None:
    ap=argparse.ArgumentParser()
    ap.add_argument("rom",type=Path)
    ap.add_argument("--range",dest="ranges",action="append",type=parse_range,
                    help="byte range START:END; repeatable. Default is Care Bears high-confidence code ranges")
    ap.add_argument("--whole-file",action="store_true",help="scan every instruction boundary in the file")
    ap.add_argument("--json",type=Path)
    args=ap.parse_args(); data=args.rom.read_bytes()
    ranges=[(0,len(data))] if args.whole_file else (args.ranges or DEFAULT_RANGES)
    refs=[]
    for start,end in ranges:
        if start&1 or end&1: raise SystemExit("µ'nSP byte ranges must be 2-byte aligned")
        off=start; end=min(end,len(data))
        while off+1<end:
            op=u16le(data,off); words=instruction_words(op)
            if words==2 and off+3<end:
                hit=direct_target(op,u16le(data,off+2))
                if hit:
                    kind,target_word=hit
                    refs.append({"source_byte":off,"source_word":off//2,"kind":kind,
                                 "target_word":target_word,"target_byte":target_word*2})
            off+=words*2
    calls=Counter(r["target_word"] for r in refs if r["kind"]=="call")
    gotos=Counter(r["target_word"] for r in refs if r["kind"]=="goto")
    report={
        "ranges":[{"start":a,"end":b} for a,b in ranges],
        "direct_calls":sum(calls.values()),"unique_call_targets":len(calls),
        "direct_gotos":sum(gotos.values()),"unique_goto_targets":len(gotos),
        "call_targets":[{"target_word":t,"target_byte":t*2,"callers":n} for t,n in calls.most_common()],
        "references":refs,
    }
    text=json.dumps(report,indent=2)
    if args.json:
        args.json.parent.mkdir(parents=True,exist_ok=True); args.json.write_text(text+"\n",encoding="utf-8")
    print(text)

if __name__=="__main__":
    main()

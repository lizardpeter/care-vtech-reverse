#!/usr/bin/env python3
"""Prioritize Care Bears native-linking work from real Ghidra calls.

Reads the original per-function corpus and C++ implementations; does NOT treat
forwarding functions as reconstructed game behavior or imply retail parity.
"""
from __future__ import annotations
import argparse
import collections
import csv
import json
import re
import tarfile
from pathlib import Path

CALL=re.compile(r'FUN_([0-9a-fA-F]{6})\s*\(')
NATIVE=re.compile(r'\bfn_([0-9a-fA-F]{6})\s*\(')

def corpus(path):
    if path.is_dir():
        for p in sorted((path/'functions').glob('*.c')):
            yield p.stem.upper(),p.read_text(encoding='utf-8')
    else:
        with tarfile.open(path,'r:gz') as archive:
            for m in sorted(archive.getmembers(),key=lambda x:x.name):
                if re.fullmatch(r'functions/[0-9a-fA-F]{6}\.c',m.name):
                    yield Path(m.name).stem.upper(),archive.extractfile(m).read().decode()

def inspect(corpus_file,cpp_dir,output,generated_manifest=None):
    original=dict(corpus(corpus_file))
    native=collections.defaultdict(set)
    for p in (cpp_dir/'src').rglob('*.cpp'):
        for addr in NATIVE.findall(p.read_text(encoding='utf-8')):
            native[addr.upper()].add(p.stem)
    forwarded=set()
    delegate_file=cpp_dir/'src/runtime/RetailDelegateBatch.cpp'
    if delegate_file.exists():
        forwarded={a.upper() for a in NATIVE.findall(delegate_file.read_text())}
    for addr in forwarded:native[addr].discard('RetailDelegateBatch')
    # Only include generated source with a successful, verified build manifest.
    if generated_manifest and generated_manifest.is_file():
        verification=json.loads(generated_manifest.read_text())
        if not verification.get('successful_compilation'):
            raise ValueError('Generated manifest has no successful compilation proof')
        for item in verification.get('functions',[]):
            native[item['address'].removeprefix('0x').upper()].add('GhidraGeneratedSimple')
    calls=collections.Counter()
    rows=[]
    for addr,text in original.items():
        body=text.partition('{')[2].rpartition('}')[0]
        outbound=[a.upper() for a in CALL.findall(body)]
        calls.update(outbound)
        has_warning='WARNING:' in text or 'halt_baddata' in text
        straight_delegate=bool(re.fullmatch(r'\s*FUN_[0-9a-fA-F]{6}\([^;]*\);\s*return;\s*',body))
        source=native.get(addr,set())
        status='native_source' if source else 'forward_only' if addr in forwarded else 'ghidra_only'
        rows.append({'address':'0x'+addr,'status':status,
                     'modules':';'.join(sorted(source)),
                     'warning':int(has_warning),
                     'straight_delegate':int(straight_delegate),
                     'outgoing_calls':len(outbound)})
    for row in rows:row['incoming_calls']=calls[row['address'][2:]]
    remaining=sorted((r for r in rows if r['status']!='native_source'),
                     key=lambda r:(-r['incoming_calls'],r['warning'],r['address']))
    output.mkdir(parents=True,exist_ok=True)
    for name,data in [('functions.csv',rows),('unresolved_frontier.csv',remaining)]:
        with (output/name).open('w',newline='',encoding='utf-8') as f:
            writer=csv.DictWriter(f,fieldnames=list(rows[0]))
            writer.writeheader();writer.writerows(data)
    summary={
        'ghidra_function_count':len(rows),
        'states':dict(collections.Counter(r['status'] for r in rows)),
        'warning_count':sum(r['warning'] for r in rows),
        'original_direct_forwarders':sum(r['straight_delegate'] for r in rows),
        'ghidra_call_sites':sum(r['outgoing_calls'] for r in rows),
        'distinct_called_targets':len(calls),
        'top_unresolved_callees':[{'address':r['address'],
                'incoming_calls':r['incoming_calls'],
                'warning':r['warning']} for r in remaining[:40]],
        'limitations':['Source registration is not binary linkage or behavioral verification.',
                       'Forwarding functions can still have missing callees.',
                       'Generator-only code is excluded unless a verified build manifest is supplied.']
    }
    (output/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('corpus',type=Path)
    parser.add_argument('reconstruction_cpp',type=Path)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--generated-manifest',type=Path)
    args=parser.parse_args()
    inspect(args.corpus,args.reconstruction_cpp,args.out,args.generated_manifest)

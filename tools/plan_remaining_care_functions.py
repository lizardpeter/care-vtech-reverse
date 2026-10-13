#!/usr/bin/env python3
"""Produce a measurable backlog from every REAL Ghidra function and linked C++ body.

Native, generated and forwarding-only code have separate statuses. Candidate
addresses, callgraph wrappers, and event metadata cannot increase native counts.
"""
from __future__ import annotations
import argparse,csv,hashlib,json,re,tarfile
from collections import Counter,defaultdict
from pathlib import Path

FN_RE=re.compile(r'\bFUN_([0-9a-fA-F]{6})\s*\(')
NATIVE_RE=re.compile(r'\bfn_([0-9a-fA-F]{6})\s*\(')
ADDR_RE=re.compile(r'functions/([0-9A-Fa-f]{6})\.c')


def analyze(corpus:Path,src_root:Path):
    with tarfile.open(corpus,'r:gz') as tar:
        files={int(m.group(1),16):tar.extractfile(item).read().decode('utf-8')
            for item in tar.getmembers() if (m:=ADDR_RE.fullmatch(item.name))}
    if len(files)!=1264:raise ValueError('Unexpected Ghidra corpus size: '+str(len(files)))
    concrete=set();forward=set()
    src=src_root/'src'
    for path in src.rglob('*.cpp'):
        body=path.read_text()
        nums={int(x,16) for x in NATIVE_RE.findall(body)}
        if path.name=='RetailDelegateBatch.cpp':forward|=nums
        else:concrete|=nums
    generated=src_root/'generated'/'manifest.json'
    if generated.exists():
        concrete.update(int(x['address'],16) for x in json.loads(generated.read_text())['functions'])
    forward-=concrete
    unknown=concrete-set(files)
    if unknown:raise ValueError('Native functions missing from corpus '+str(sorted(unknown)))
    callers=defaultdict(set)
    for addr,body in files.items():
        # References in function definitions are ignored; only body callsites.
        for target in {int(x,16) for x in FN_RE.findall(body.split('{',1)[1])}:
            if target in files:callers[target].add(addr)
    rows=[]
    for addr,body in sorted(files.items()):
        calls={int(x,16) for x in FN_RE.findall(body.split('{',1)[1])}
        unresolved=[target for target in calls if target not in concrete]
        state=('native' if addr in concrete else
               'forward_only' if addr in forward else 'ghidra_only')
        rows.append({'address':f'0x{addr:06X}','status':state,
                     'callers':len(callers[addr]),'callee_count':len(calls),
                     'unresolved_callees':len(unresolved),
                     'sha256':hashlib.sha256(body.encode()).hexdigest(),
                     'candidate_priority':len(callers[addr])*2-len(unresolved)})
    rows.sort(key=lambda x:(x['status']=='native',-x['candidate_priority'],x['address']))
    manifest={'schema':'care-reconstruction-native-backlog-v1',
              'ghidra_functions':len(files),'native_address_bodies':len(concrete),
              'forward_only':len(forward),
              'ghidra_only':len(files)-len(concrete)-len(forward),
              'caveat':'Compiled native bodies are not yet retail-equivalent; forwarding-only entries are not full reimplementations.'}
    return manifest,rows


def main():
    parser=argparse.ArgumentParser();parser.add_argument('corpus',type=Path)
    parser.add_argument('source_root',type=Path);parser.add_argument('output',type=Path)
    args=parser.parse_args()
    meta,rows=analyze(args.corpus,args.source_root)
    args.output.mkdir(parents=True,exist_ok=True)
    (args.output/'manifest.json').write_text(json.dumps(meta,indent=2)+'\n')
    with (args.output/'priorities.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=rows[0].keys());writer.writeheader();writer.writerows(rows)
    print(json.dumps(meta,indent=2))
if __name__=='__main__':main()

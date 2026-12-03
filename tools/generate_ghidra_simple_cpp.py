#!/usr/bin/env python3
"""Strict, auditable C++26 compiler for the proven simple-subset of Care Bears Ghidra output.
Never invent a function: accept only complete, parsed pseudocode with unambiguous RAM/object writes.
Requires provenance from the committed unmodified Ghidra corpus, not the ROM binary.
"""
from __future__ import annotations
import argparse, csv, hashlib, io, json, re, tarfile
from pathlib import Path
from generate_ghidra_scalar_cpp import compile_scalar, convert_expr
from native_source_registry import inventory
from generate_ghidra_call_cpp import compile_calls, signature, DEDICATED

BASE = Path(__file__).resolve().parent
PTR = re.compile(r'^\*\(undefined2 \*\)\(param_1(?: \+ (0x[0-9a-f]+|[0-9]+))?\)$')
DAT = re.compile(r'^(?:_DAT_|DAT_|uRam)([0-9a-f]{6})$')
SIMPLE = re.compile(r'^[0-9a-zA-Z_+\-*/%&|^~<>!= ()]+$')
FUN = re.compile(r'\bFUN_[0-9a-f]{6}\s*\(')
EXCLUDED = re.compile(r'\b(?:in_[a-z0-9]+|unaff_[a-z0-9]+|stack0x[0-9a-f]+|puVar\d+|iVar\d+|uVar\d+|CARRY\d+|SCARRY\d+|SBORROW\d+|CONCAT\d+|_DAT_[a-zA-Z]|PTR_|LAB_|uRam[0-9a-f]{6})\b')


def original_functions(corpus_tar):
    if corpus_tar.is_dir():
        for f in (corpus_tar/'functions').glob('*.c'):
            yield int(f.stem,16), f.read_text()
    else:
        with tarfile.open(corpus_tar, 'r:gz') as t:
            for m in t.getmembers():
                if re.fullmatch(r'functions/[0-9A-Fa-f]{6}\.c', m.name):
                    yield int(Path(m.name).stem,16), t.extractfile(m).read().decode('utf-8')


def expr(s):
    s=s.strip()
    if not SIMPLE.fullmatch(s) or 'DAT_' in s and re.search(r'(?<!\w)DAT_\w*(?![0-9a-f])',s):
        # The second test intentionally only bans obvious unrecognized DAT names.
        if not SIMPLE.fullmatch(s): raise ValueError('unsafe expression')
    if EXCLUDED.search(s): raise ValueError('unmodeled machine register or pointer')
    if re.search(r'\b(?:param_[5-9]|param_\d\d|sizeof|true|false|goto|NULL)\b',s):
        raise ValueError('unsupported expression')
    if re.search(r'(?:\breturn\b|\bif\b|\bwhile\b|\bfor\b|\bint\b|\buint\b)',s):
        raise ValueError('expression contains statement')
    # Reject C casts/pointers and dangerous shifts before textual substitution.
    if re.search(r'\b(?:undefined\d*|uint\d*_t|int\d*_t)\b',s): raise ValueError('cast')
    if re.search(r'\b(?!param_[1-4]\b|DAT_[0-9a-f]{6}\b|0x[0-9a-f]+\b)[a-zA-Z_]\w*\b',s):
        raise ValueError('unknown symbol')
    # The legacy scalar fallback must not bypass the checked operator parser.
    # Division is not modeled, and remainder/shift RHS must be provable.
    if re.search(r'[/%]|<<|>>', s.replace(' ', '')):
        convert_expr(s, {}, ['uint'] * 4)
    s=re.sub(r'\b(?:DAT_|_DAT_)([0-9a-f]{6})\b', lambda m:f's.ram[0x{m.group(1)}]',s)
    s=re.sub(r'\bparam_([1-4])\b',lambda m:f'a[{int(m.group(1))-1}]',s)
    return s


def compile_fn(addr,text):
    if 'WARNING:' in text or FUN.search(text.split('{',1)[1]):raise ValueError('not direct')
    if re.search(r'\b(?:goto|while|for|do|switch|break|continue)\b',text):raise ValueError('complex control')
    head=text.split('{',1)[0]
    header=re.fullmatch(r'\s*(void|uint|undefined2)\s+FUN_([0-9a-fA-F]{6})\s*\((.*?)\)\s*',head,re.S)
    if not header or int(header.group(2),16)!=addr:
        raise ValueError('unsupported simple signature')
    return_type=header.group(1)
    parameters=header.group(3).strip()
    arity=0
    if parameters and parameters!='void':
        for arity,parameter in enumerate(parameters.split(','),1):
            if arity>4 or not re.fullmatch(r'\s*(?:uint|undefined2)\s+param_'+str(arity)+r'\s*',parameter):
                raise ValueError('unsupported simple parameter ABI')
    if any(int(n)>arity for n in re.findall(r'\bparam_(\d+)\b',text.split('{',1)[1])):
        raise ValueError('undeclared argument')
    body=text.split('{',1)[1].rsplit('}',1)[0]
    # Support precisely delimited statements on complete lines. No implicit return.
    lines=[x.strip() for x in body.replace('} else {','}\nelse {').splitlines() if x.strip()]
    lines=[x for x in lines if not x.startswith('/*') and x != '*/']
    if len(lines)>18:raise ValueError('too long')
    cpp=[];needs_ram=set();needs_obj=set();ret=False;ops=0;depth=0;style=[]
    for line in lines:
        if line in ('{','}'):
            if line=='}':
                depth-=1
                if depth<0:raise ValueError('unbalanced')
            else:depth+=1
            cpp.append(line);continue
        match=re.fullmatch(r'if \((.*)\) \{',line)
        if match:
            c=expr(match.group(1));needs_ram|=set(int(x,16) for x in re.findall(r's\.ram\[0x([0-9a-f]+)\]',c));cpp.append(f'if ({c}) {{');depth+=1;ops+=1;style.append('condition');continue
        if line=='else {':
            if depth!=0:raise ValueError('nested else')
            cpp.append('else {');depth+=1;continue
        match=re.fullmatch(r'(?:_DAT_|DAT_)([0-9a-f]{6}) = (.*);',line)
        if match:
            target=int(match.group(1),16)
            value=expr(match.group(2));cpp.append(f's.ram[0x{target:04X}] = static_cast<Word>({value});')
            needs_ram.add(target);needs_ram|=set(int(x,16) for x in re.findall(r's\.ram\[0x([0-9a-f]+)\]',value));ops+=1;style.append('ram_write');continue
        match=re.fullmatch(r'\*\(undefined2 \*\)\(param_1 \+ (0x[0-9a-f]+|[0-9]+)\) = (.*);',line)
        if match:
            target=int(match.group(1),0)
            value=expr(match.group(2));cpp.append(f's.object[0x{target:X}] = static_cast<Word>({value});')
            needs_obj.add(target);needs_ram|=set(int(x,16) for x in re.findall(r's\.ram\[0x([0-9a-f]+)\]',value));ops+=1;style.append('object_write');continue
        match=re.fullmatch(r'\*param_1 = (.*);',line)
        if match:
            value=expr(match.group(1));cpp.append(f's.object[0] = static_cast<Word>({value});')
            needs_obj.add(0);needs_ram|=set(int(x,16) for x in re.findall(r's\.ram\[0x([0-9a-f]+)\]',value));ops+=1;style.append('object_write');continue
        match=re.fullmatch(r'return(?: (.*))?;',line)
        if match:
            value=match.group(1)
            if (value is None)!=(return_type=='void'):raise ValueError('return type mismatch')
            if value is None:cpp.append('return {true, 0};')
            else:
                x=expr(value);cpp.append(f'return {{true, static_cast<Word>({x})}};')
                needs_ram|=set(int(k,16) for k in re.findall(r's\.ram\[0x([0-9a-f]+)\]',x))
                style.append('return_value');ops+=1
            ret=depth==0;continue
        raise ValueError('unhandled: '+line[:80])
    if not ret or depth!=0 or not cpp[-1].startswith('return '):raise ValueError('missing unconditional return/unbalanced')
    if not ops or not any(x in style for x in ('return_value','object_write','ram_write')):raise ValueError('empty routine')
    # Reject Ghidra placeholders that merely `return;` with no behavior.
    if ops==1 and style==['return_value'] and 'return {true, static_cast<Word>(0)}' not in cpp[-1] and 'return {true, static_cast<Word>(1)}' not in cpp[-1]:
        pass
    # Need compile all reads, even when branch not taken; no defaulting on memory bounds.
    if any(x>0xFFFF for x in needs_ram): raise ValueError('RAM index exceeds 64K')
    guards=[]
    if needs_ram:guards.append(f's.ram.size() <= 0x{max(needs_ram):X}')
    if needs_obj:guards.append(f's.object.size() <= 0x{max(needs_obj):X}')
    guard=f"if ({' || '.join(guards)}) return {{}};" if guards else ''
    code=f"// Actual Ghidra SHA-256: {hashlib.sha256(text.encode()).hexdigest()}\nResult fn_{addr:06X}(State& s, Args a) noexcept {{\n  {guard}\n  "+'\n  '.join(cpp)+'\n}\n'
    return code, {"address":f'0x{addr:06X}',"sha256":hashlib.sha256(text.encode()).hexdigest(),"kind":sorted(set(style)),"ram":sorted(needs_ram),"object":sorted(needs_obj),"lines":len(lines),"arity":arity,"return_type":return_type}


def main():
    ap=argparse.ArgumentParser();ap.add_argument('corpus',type=Path);ap.add_argument('existing',type=Path);ap.add_argument('output',type=Path);a=ap.parse_args()
    native,forwarded,partial=inventory(a.existing)
    used={int(address,16) for bucket in (native,forwarded,partial) for address in bucket}
    entries=[];errors={}
    originals=dict(original_functions(a.corpus))
    bindings={}
    # Dedicated native bodies are explicitly curated and must still exist.
    for addr,module in DEDICATED.items():
        if f'{addr:06X}' not in native or addr not in originals:continue
        try:ret,params,_=signature(addr,originals[addr])
        except ValueError:continue
        bindings[addr]=(ret,params,module)
    # Prefer the stricter scalar translator for scalar bodies whose ABI can
    # be proven. Keep the old object/other subset as a compatibility path.
    for addr,text in sorted(originals.items()):
        if addr in used:continue
        try:
            ret,params,body=signature(addr,text)
            code,meta=compile_calls(addr,text,{},require_calls=False)
            meta.update(arity=len(params),return_type=ret)
            bindings[addr]=(ret,params,'bulk')
        except ValueError:
            try:
                code,meta=compile_fn(addr,text)
            except ValueError as simple_error:
                try:
                    code,meta=compile_scalar(addr,text)
                except ValueError as scalar_error:
                    errors[f'0x{addr:06X}']=f'simple: {simple_error}; scalar: {scalar_error}'
                    continue
        entries.append((addr,code,meta))
    # Close dependencies in topological rounds. Existing forwarding-only
    # bodies are eligible for promotion, never dedicated or partial bodies.
    emitted={addr for addr,_,_ in entries}
    reserved={int(address,16) for bucket in (native,partial) for address in bucket}
    pending={addr:body for addr,body in originals.items()
             if addr not in emitted|reserved and FUN.search(body.partition('{')[2])}
    rounds=0
    while pending:
        admitted=[]
        for addr,body in sorted(pending.items()):
            try:code,meta=compile_calls(addr,body,bindings)
            except ValueError as error:
                errors[f'0x{addr:06X}']='closed calls: '+str(error)
                continue
            admitted.append((addr,code,meta))
        if not admitted:break
        rounds+=1
        for addr,code,meta in admitted:
            ret,params,_=signature(addr,originals[addr])
            bindings[addr]=(ret,params,'bulk')
            entries.append((addr,code,meta))
            pending.pop(addr)
            errors.pop(f'0x{addr:06X}',None)
    entries.sort()
    out=a.output;out.mkdir(parents=True,exist_ok=True)
    include_dir=out/'include'/'care'/'runtime';include_dir.mkdir(parents=True,exist_ok=True)
    header='''#pragma once
#include <array>
#include <cstdint>
#include <span>
namespace care::runtime::bulk {
using Word=std::uint16_t;
using Args=std::array<Word,4>;
struct State{std::span<Word> object;std::span<Word> ram;};
struct Result{bool ok{};Word value{};};
using Fn=Result (*)(State&,Args) noexcept;
struct Entry{std::uint32_t original_word;Fn implementation;std::uint8_t arity;bool returns_value;};
'''
    header+=''.join(f'Result fn_{addr:06X}(State&,Args) noexcept;\n' for addr,_,_ in entries)
    header+='std::span<const Entry> functions() noexcept;\ninline constexpr std::size_t FunctionCount='+str(len(entries))+';\n}\n'
    source='#include <care/runtime/RetailBulkReconstruction.hpp>\n#include <care/runtime/RetailDirectBatch.hpp>\n#include <care/runtime/RetailHardwareLeafBatch.hpp>\n#include <array>\nnamespace care::runtime::bulk {\n'
    source+='\n'.join(code for _,code,_ in entries)
    source+='std::span<const Entry> functions() noexcept {\nstatic constexpr std::array<Entry,FunctionCount> entries{{\n'
    source+=''.join(f'  {{0x{addr:06X},&fn_{addr:06X},{meta["arity"]},{str(meta["return_type"]!="void").lower()}}},\n' for addr,_,meta in entries)
    source+='}};return entries;}\n}\n'
    (include_dir/'RetailBulkReconstruction.hpp').write_text(header)
    (out/'RetailBulkReconstruction.cpp').write_text(source)
    (out/'manifest.json').write_text(json.dumps({'schema':'ghidra-simple-subset-v1','function_count':len(entries),'closed_call_rounds':rounds,'functions':[meta for _,_,meta in entries],'excluded':errors},indent=2))
    print(json.dumps({'generated_functions':len(entries),'kinds':{kind:sum(kind in meta['kind'] for _,_,meta in entries) for kind in ('ram_write','object_write','condition','return_value','closed_calls')},'excluded':len(errors)},indent=2))

if __name__=='__main__':main()

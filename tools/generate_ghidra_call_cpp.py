"""Closed, by-value original-call reconstruction, without a CPU interpreter.

Only functions with a complete supported body and a statically resolved
callee ABI are emitted. Dedicated bindings are deliberately explicit.
Generated-to-generated edges are resolved by a fixed-point pass; cycles and
unresolved register/stack arguments remain outside the emitted graph.
"""
from __future__ import annotations
import hashlib
import re
from generate_ghidra_scalar_cpp import HEADER, DECL, TYPE, convert_expr

# Explicit existing native function bindings, not guessed from addresses.
# The original signature is additionally checked in the corpus.
# Object-pointer signatures and ambiguous implicit-register functions are
# intentionally excluded even if a dedicated model exists.
DEDICATED = {
    0x00A382: 'direct', 0x00A655: 'direct', 0x00A772: 'direct',
    0x00A7C2: 'direct', 0x00ACB3: 'direct', 0x00CB29: 'direct',
    0x00D9D4: 'direct', 0x00D9DC: 'direct', 0x00DA01: 'direct',
    0x014A46: 'direct', 0x014A4E: 'direct', 0x014A5E: 'direct',
    0x0156B4: 'direct', 0x015797: 'direct', 0x0157A1: 'direct',
    0x01C709: 'direct', 0x01C904: 'direct', 0x01C98E: 'direct',
    0x01D77D: 'direct', 0x025C9F: 'direct', 0x025CB9: 'direct',
    0x026E62: 'direct', 0x02835B: 'direct', 0x02A4EB: 'direct',
    0x02A5E2: 'direct', 0x02B88B: 'direct', 0x02B897: 'direct',
    0x02B8A3: 'direct', 0x00A3CD: 'leaf', 0x00A3E4: 'leaf',
    0x00A7B1: 'leaf', 0x00AC0E: 'leaf', 0x00D9E4: 'leaf',
    0x01670C: 'leaf', 0x01FEC0: 'leaf', 0x01FED6: 'leaf',
    0x02436B: 'leaf', 0x024393: 'leaf', 0x02B224: 'leaf',
    0x02B2D8: 'leaf',
}
CALL = re.compile(r'FUN_([0-9a-fA-F]{6})\s*\((.*)\)', re.S)
ASSIGN = re.compile(r'([A-Za-z]\w*)\s*=\s*(.+);')
BAD = re.compile(r'\b(?:goto|while|for|do|switch|break|continue|in_\w+|unaff_\w+|extraout_\w+|CARRY2|SCARRY2|SBORROW2|CONCAT\w*|halt_baddata)\b')

def signature(addr, text):
    if 'WARNING:' in text or BAD.search(text):
        raise ValueError('Unresolved machine ABI')
    head, sep, body = text.partition('{')
    m = HEADER.fullmatch(head)
    if not sep or not m or int(m[2],16)!=addr or not body.rstrip().endswith('}'):
        raise ValueError('Invalid by-value signature')
    types=[]
    if m[3].strip() not in ('', 'void'):
        for i, p in enumerate(m[3].split(','),1):
            match=re.fullmatch(r'\s*(int|uint|bool|undefined2)\s+param_([0-9]+)\s*',p)
            if not match or int(match[2])!=i or i>4:
                raise ValueError('Non-scalar parameter ABI')
            types.append(match[1])
    if 'bool' in types:raise ValueError('Boolean parameter ABI not normalized')
    return m[1],types,body.rsplit('}',1)[0]

def split_args(s):
    if not s.strip(): return []
    out=[]; start=0; depth=0
    for i,c in enumerate(s):
        if c=='(': depth+=1
        elif c==')': depth-=1
        elif c==',' and depth==0:
            out.append(s[start:i].strip()); start=i+1
        if depth<0: raise ValueError('Unbalanced call arguments')
    if depth: raise ValueError('Unbalanced call arguments')
    out.append(s[start:].strip())
    return out

def compile_calls(addr, text, bindings, *, require_calls=True):
    """bindings: original address -> (return type, argument types, module)."""
    ret, params, body=signature(addr,text)
    if '/*' in body or '//' in body:
        raise ValueError('Comments in call body')
    body=body.replace('} else {','}\nelse {')
    lines=[x.strip() for x in body.splitlines() if x.strip()]
    if len(lines)>90: raise ValueError('Call body too long')
    locals_={}; assigned=set(); refs=set(); callees=[]; code=[]; frames=[]
    started=False; final=False; serial=0; effects=0
    def expr(s):
        # Until expression typing is generalized, reject ambiguous unsigned
        # relational RAM comparisons, multiplication, division and shifts.
        if re.search(r'[*%/]|<<|>>',s):
            raise ValueError('Unproven arithmetic in call body')
        comparison=re.search(r'==|!=|<=|>=|(?<![<>=!])[<>](?![=<])',s)
        if comparison:
            if re.search(r'(?<![<>=!])[<>](?![=<])',s) and 'DAT_' in s:
                raise ValueError('Ambiguous RAM comparison')
            # The host has 32-bit int promotions. Do not silently compare
            # a signed 16-bit value or -1 against an unsigned RAM word.
            signed=any(t=='int' and re.search(r'\b'+re.escape(v)+r'\b',s)
                       for v,t in locals_.items()) or any(
                t=='int' and re.search(r'\bparam_'+str(i+1)+r'\b',s)
                for i,t in enumerate(params))
            unsigned=('DAT_' in s or any(t in ('uint','undefined2') and
                re.search(r'\b'+re.escape(v)+r'\b',s) for v,t in locals_.items())
                or any(t in ('uint','undefined2') and
                re.search(r'\bparam_'+str(i+1)+r'\b',s) for i,t in enumerate(params)))
            if (signed and unsigned) or (unsigned and '-' in s):
                raise ValueError('Mixed signed word comparison')
            if signed and any(int(n,0)>0x7FFF for n in re.findall(r'\b(?:0x[0-9a-fA-F]+|[0-9]+)\b',s)):
                raise ValueError('Signed comparison to high word literal')
            if '+' in s or re.search(r'\w\s*-',s):
                raise ValueError('Unproven intermediate word wrapping')
        if any(v not in assigned for v in locals_ if re.search(r'\b'+re.escape(v)+r'\b',s)):
            raise ValueError('Read before definite assignment')
        val, addresses=convert_expr(s,locals_,params);refs.update(addresses)
        return val
    def put(s): code.append('  '*(len(frames)+1)+s)
    def value(s):
        nonlocal serial
        m=CALL.fullmatch(s)
        if not m: return expr(s)
        return call(m,True)
    def call(m, needs_value):
        nonlocal serial
        target=int(m[1],16)
        if target not in bindings or target==addr:
            raise ValueError(f'Unclosed callee 0x{target:06X}')
        kind, types, module=bindings[target]
        args=split_args(m[2])
        if len(args)!=len(types) or (needs_value and kind=='void'):
            raise ValueError(f'Unproven call ABI 0x{target:06X}')
        args_cpp=', '.join('static_cast<Word>('+expr(a)+')' for a in args)
        serial+=1; result=f'call_{serial}'
        if module=='bulk':
            put(f'const auto {result}=fn_{target:06X}(s, Args{{{args_cpp}}});')
        else:
            put(f'const auto {result}={module}::fn_{target:06X}(native_memory, {module}::Args{{{args_cpp}}});')
        put(f'if(!{result}.ok) return {{}};')
        callees.append(target)
        return result+'.value'
    i=0
    while i<len(lines):
        line=lines[i]; i+=1
        if final: raise ValueError('Statements after unconditional return')
        d=DECL.fullmatch(line)
        if d and not started:
            typ,var=d.groups()
            if var in locals_ or var.startswith(('DAT_','param_','call_','native_')):
                raise ValueError('Conflicting local')
            locals_[var]=typ;put(f'{TYPE[typ]} {var}{{}};');continue
        started=True
        if line.startswith('if (') and line.endswith(') {'):
            put('if ('+expr(line[4:-3])+') {')
            frames.append((set(assigned),None));continue
        if line=='}':
            if not frames: raise ValueError('Unbalanced branch')
            before, yes=frames.pop()
            if yes is not None: assigned.intersection_update(yes)
            elif i<len(lines) and lines[i]=='else {':
                yes=set(assigned);assigned=set(before)
                put('} else {');frames.append((before,yes));i+=1;continue
            else: assigned.intersection_update(before)
            put('}');continue
        m=ASSIGN.fullmatch(line)
        if m:
            dest,source=m.groups()
            if dest in locals_:
                v=value(source);put(f'{dest} = static_cast<{TYPE[locals_[dest]]}>({v});')
                assigned.add(dest)
            elif re.fullmatch(r'DAT_[0-9a-fA-F]{6}',dest):
                n=int(dest[4:],16)
                if n>0xFFFF: raise ValueError('Non-near address')
                v=value(source);refs.add(n);put(f's.ram[0x{n:04X}] = static_cast<Word>({v});');effects+=1
            else: raise ValueError('Unsupported assignment target')
            continue
        m=CALL.fullmatch(line[:-1]) if line.endswith(';') else None
        if m:
            call(m,False);continue
        m=re.fullmatch(r'return(?: (.+))?;',line)
        if m:
            if (m[1] is None)!=(ret=='void'): raise ValueError('Return ABI mismatch')
            v=value(m[1]) if m[1] else '0'
            if m[1]:effects+=1
            if ret=='bool':v=f'({v}) != 0'
            put(f'return {{true,static_cast<Word>({v})}};')
            final=not frames;continue
        raise ValueError('Unsupported call statement: '+line[:80])
    if frames or not final or (require_calls and not callees) or (not callees and not effects):
        raise ValueError('Missing complete call-bearing body')
    digest=hashlib.sha256(text.encode()).hexdigest()
    prefix=[f'// Original Ghidra SHA-256: {digest}',
            f'Result fn_{addr:06X}(State& s, Args a) noexcept {{','  (void)s; (void)a;']
    if refs:prefix.append(f'  if(s.ram.size() <= 0x{max(refs):04X}) return {{}};')
    if any(bindings[t][2]!='bulk' for t in callees):
        prefix.append('  direct::State native_memory{s.object,s.ram};')
    return '\n'.join(prefix+code+['}'])+'\n', {
        'address':f'0x{addr:06X}','sha256':digest,'kind':['closed_calls' if callees else 'scalar_control'],
        'ram':sorted(refs),'object':[],'lines':len(lines),'arity':len(params),
        'return_type':ret,'callees':[f'0x{x:06X}' for x in callees],
        'generator':'closed_calls_v1' if callees else 'closed_scalar_v1'}

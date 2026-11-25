#!/usr/bin/env python3
"""Strict second-pass SPG2xx scalar/control-flow translator for Ghidra C.

Only word/boolean locals, fixed RAM globals, by-value arguments, explicit
braced if/else control flow, and safe scalar expressions. No inferred ABI,
hardware registers, pointers, loops, calls, implicit globals, or casts.
"""
from __future__ import annotations
import hashlib
import re

TOKEN = re.compile(r'\s*(DAT_[0-9a-fA-F]{6}|param_[1-4]|0x[0-9a-fA-F]+[uU]?|[0-9]+[uU]?|[A-Za-z][A-Za-z0-9_]*|==|!=|<=|>=|&&|\|\||<<|>>|[()+*%&|^~!<>=\-])')
HEADER = re.compile(r'\s*(void|bool|int|uint|undefined2)\s+FUN_([0-9a-fA-F]{6})\s*\((.*?)\)\s*', re.S)
DECL = re.compile(r'(bool|int|uint|undefined2)\s+([a-zA-Z][a-zA-Z0-9_]*)\s*;')
TYPE = {'bool': 'bool', 'int': 'std::int16_t', 'uint': 'Word', 'undefined2': 'Word'}


def parenthesize(tokens: list[str]) -> str:
    """Pratt parser preserving C operator precedence with explicit grouping."""
    precedence = {'||': 1, '&&': 2, '|': 3, '^': 4, '&': 5,
                  '==': 6, '!=': 6, '<': 7, '>': 7, '<=': 7, '>=': 7,
                  '<<': 8, '>>': 8, '+': 9, '-': 9, '*': 10, '%': 10}
    pointer = 0
    def expression(threshold: int = 0) -> str:
        nonlocal pointer
        if pointer >= len(tokens):
            raise ValueError('Incomplete expression')
        atom = tokens[pointer]
        pointer += 1
        if atom == '(':
            lhs = expression()
            if pointer >= len(tokens) or tokens[pointer] != ')':
                raise ValueError('Unmatched parentheses')
            pointer += 1
            lhs = f'({lhs})'
        elif atom in ('!', '~', '+', '-'):
            lhs = f'({atom}{expression(11)})'
        elif atom in precedence or atom == ')':
            raise ValueError('Unexpected operator')
        else:
            lhs = atom
        while pointer < len(tokens) and tokens[pointer] in precedence:
            operator = tokens[pointer]
            level = precedence[operator]
            if level < threshold:
                break
            pointer += 1
            rhs = expression(level + 1)
            lhs = f'({lhs} {operator} {rhs})'
        return lhs
    result = expression()
    if pointer != len(tokens):
        raise ValueError('Malformed expression suffix')
    return result


def convert_expr(source: str, locals_: dict[str, str], param_types: list[str]) -> tuple[str,set[int]]:
    pos = 0
    out: list[str] = []
    addresses: set[int] = set()
    while pos < len(source):
        match = TOKEN.match(source, pos)
        if not match:
            if source[pos:].strip() == '': break
            raise ValueError('Unsupported source expression')
        tok = match.group(1)
        pos = match.end()
        if re.fullmatch(r'DAT_[0-9a-fA-F]{6}', tok):
            addr = int(tok[4:], 16)
            if addr > 0xffff: raise ValueError('Unmapped 16-bit RAM address')
            addresses.add(addr)
            out.append(f's.ram[0x{addr:04X}]')
        elif re.fullmatch(r'param_[1-4]', tok):
            i = int(tok[-1])-1
            if i >= len(param_types): raise ValueError('Invalid parameter number')
            out.append(f'static_cast<std::int16_t>(a[{i}])' if param_types[i] == 'int'
                       else f'(a[{i}] != 0)' if param_types[i] == 'bool' else f'a[{i}]')
        elif tok in locals_:
            out.append(tok)
        elif re.fullmatch(r'(?:0x[0-9a-fA-F]+|[0-9]+)[uU]?', tok):
            out.append(tok)
        elif tok in {'(', ')', '+', '-', '*', '%', '&', '|', '^', '~', '!', '<', '>',
                     '<=', '>=', '==', '!=', '&&', '||', '<<', '>>'}:
            out.append(tok)
        else:
            raise ValueError('Unsupported symbol: ' + tok)
    if not out or out.count('(') != out.count(')'):
        raise ValueError('Invalid expression grouping')
    if '<<' in out or '>>' in out:
        for i, tok in enumerate(out):
            if tok in ('<<','>>') and (i+1>=len(out) or not re.fullmatch(r'(?:0x[0-9a-fA-F]+|[0-9]+)',out[i+1])):
                raise ValueError('Unbounded shift amount')
            if tok in ('<<','>>') and int(out[i+1],0)>15:
                raise ValueError('Unsafe shift amount')
    return parenthesize(out),addresses


def compile_scalar(addr: int, text: str):
    if 'WARNING:' in text or 'halt_baddata' in text:
        raise ValueError('Decompiler warning')
    if re.search(r'\b(?:goto|do|while|for|switch|break|continue|in_[a-zA-Z0-9_]+|unaff_[a-zA-Z0-9_]+|stack0x\w+|CARRY2|SCARRY2|SBORROW2|CONCAT\w*)\b', text):
        raise ValueError('Unmodeled flow or registers')
    if text.count('{')<1 or text.count('{')!=text.count('}'):
        raise ValueError('Unbalanced Ghidra function')
    head,_,rest=text.partition('{')
    match=HEADER.fullmatch(head)
    if match is None or int(match.group(2),16)!=addr:
        raise ValueError('Unsupported C signature')
    return_type=match.group(1)
    declared=match.group(3).strip()
    params=[]
    if declared and declared!='void':
        for index,item in enumerate(declared.split(','),1):
            param=re.fullmatch(r'\s*(int|uint|bool|undefined2)\s+param_([0-9]+)\s*',item)
            if not param or int(param.group(2))!=index or index>4:
                raise ValueError('Unresolved pointer or parameter ABI')
            params.append(param.group(1))
    body=rest.rsplit('}',1)[0]
    if '/*' in body or '*/' in body or '//' in body:
        raise ValueError('Comments in scalar control body')
    body=body.replace('} else if', '}\nelse if').replace('} else {', '}\nelse {')
    lines=[x.strip() for x in body.splitlines() if x.strip()]
    if len(lines)>55: raise ValueError('Scalar function too long')
    locals_: dict[str,str]={}
    code=[]
    addresses:set[int]=set()
    declared_values:set[str]=set()
    started=False
    level=0
    returned_last=False
    mutations=0
    conditions=0
    for line in lines:
        dec=DECL.fullmatch(line)
        if dec and not started:
            typ,var=dec.groups()
            if var in locals_ or var.startswith(('param_','DAT_')) or len(locals_)>=5:
                raise ValueError('Ambiguous or excessive locals')
            locals_[var]=typ
            code.append(f'  {TYPE[typ]} {var}{{}};')
            continue
        started=True
        if line=='}':
            if level<1: raise ValueError('Unbalanced conditional close')
            level-=1
            code.append('  '*level+'}')
            returned_last=False
            continue
        condition=None
        opening=False
        if line.startswith('if (') and line.endswith(') {'):
            condition=line[4:-3];prefix='if';opening=True
        elif line.startswith('else if (') and line.endswith(') {'):
            condition=line[9:-3];prefix='else if';opening=True
        elif line=='else {':
            prefix='else';opening=True
        if opening:
            if condition is not None:
                if any(var not in declared_values for var in locals_ if re.search(r'\b'+re.escape(var)+r'\b',condition)):
                    raise ValueError('Local read before unconditional assignment')
                expr,refs=convert_expr(condition,locals_,params)
                addresses |= refs
                if re.search(r'DAT_[0-9a-fA-F]{6}',condition) and re.search(r'(?<![<>=!])[<>](?![=<])',condition):
                    raise ValueError('Ambiguous signed RAM comparison')
                code.append('  '*level+f'{prefix} ({expr}) '+'{')
                conditions+=1
            else:
                code.append('  '*level+'else {')
            level+=1
            returned_last=False
            continue
        assign=re.fullmatch(r'([a-zA-Z][a-zA-Z0-9_]*|DAT_[0-9a-fA-F]{6})\s*=\s*(.+);',line)
        if assign:
            target,value=assign.groups()
            if target not in locals_ and not re.fullmatch(r'DAT_[0-9a-fA-F]{6}',target):
                raise ValueError('Unknown assignment destination')
            if any(var not in declared_values for var in locals_ if re.search(r'\b'+re.escape(var)+r'\b',value)):
                raise ValueError('Local read before unconditional assignment')
            expr,refs=convert_expr(value,locals_,params)
            addresses |= refs
            if target in locals_:
                if level or conditions:
                    raise ValueError('Local assignment requires proof of dominance')
                code.append(f'  {target} = static_cast<{TYPE[locals_[target]]}>({expr});')
                declared_values.add(target)
            else:
                n=int(target[4:],16)
                if n>0xffff:raise ValueError('RAM outside logical word space')
                addresses.add(n)
                code.append('  '*level+f's.ram[0x{n:04X}] = static_cast<Word>({expr});')
                mutations+=1
            returned_last=False
            continue
        result=re.fullmatch(r'return(?:\s+(.+))?;',line)
        if result:
            value=result.group(1)
            if value is None:
                if return_type!='void':raise ValueError('Missing original return value')
                code.append('  '*level+'return {true,0};')
            else:
                if return_type=='void':raise ValueError('Value returned from void function')
                if any(var not in declared_values for var in locals_ if re.search(r'\b'+re.escape(var)+r'\b',value)):
                    raise ValueError('Uninitialized return local')
                expr,refs=convert_expr(value,locals_,params)
                addresses |=refs
                cast=f'({expr}) != 0' if return_type=='bool' else expr
                code.append('  '*level+f'return {{true,static_cast<Word>({cast})}};')
                mutations+=1
            returned_last = level==0
            continue
        raise ValueError('Unrecognized scalar statement: '+line[:80])
    if level!=0 or not returned_last or mutations==0:
        raise ValueError('Missing proven function effect or unconditional return')
    guard=''
    if addresses: guard=f'  if(s.ram.size() <= 0x{max(addresses):04X}) return {{}};\n'
    cpp=f'// Ghidra source SHA-256: {hashlib.sha256(text.encode()).hexdigest()}\nResult fn_{addr:06X}(State& s, Args a) noexcept {{\n  (void)s; (void)a;\n'+guard+'\n'.join(code)+'\n}\n'
    return cpp, {'address':f'0x{addr:06X}', 'sha256':hashlib.sha256(text.encode()).hexdigest(), 'kind':['scalar_control'], 'ram':sorted(addresses),'object':[], 'lines':len(lines),'generator':'scalar_control_v1','arity':len(params)}

#!/usr/bin/env python3
"""Lift u'nSP (ISA 1.0) functions of the cartridge to structured C++.

Input: the assembled cartridge image and the function entries of the Ghidra
corpus. Output (generated, never edited by hand): src/lifted.

Per function:
  1. trace the control flow graph (jump tables included);
  2. evaluate every block symbolically over registers, flags, DS and stack
     slots, with a function-wide constant / frame-address propagation, so
     stack slots become arguments (a[n]) and locals;
  3. solve inputs (stack arguments, registers), preserved registers and the
     results its callers really use, over the whole program;
  4. fold expressions, drop dead values, restructure into if / loops / switch.

A local whose address is taken lives in RAM at the original's own frame
address (Frame); every other stack word is a C++ variable.

The result is only a claim: tests/differential/lifted_functions_diff compares
each function with the cartridge code.
"""
from __future__ import annotations
import argparse, struct, sys
from collections import defaultdict
from pathlib import Path

sys.setrecursionlimit(100000)
REG = ['sp', 'r1', 'r2', 'r3', 'r4', 'bp', 'sr', 'pc']
FLAGS = ('fN', 'fZ', 'fS', 'fC')
DSREG = 0x3D2F


# Entries the Ghidra corpus does not list: the interrupt handlers the cartridge's
# vectors (0xFFF8..0xFFFF) name. They end with RETI and keep every register.
INTERRUPTS = {0x00AE99: 'unused', 0x00AE9A: 'IRQ7 timebase', 0x00AEC5: 'IRQ0 video',
              0x00AF1F: 'IRQ3 UART and ADC', 0x00AF3C: 'IRQ5 external'}
# Not lifted, but written by hand (src/machine/HandWritten.cpp): tail jumps through a
# (SR, PC) pair among the caller's own arguments; the words the callers push.
EXTERNAL = {0x02A561: 2, 0x02A565: 10, 0x02A569: 3, 0x02A56D: 3}


class LiftError(Exception):
    pass


class Rom:
    def __init__(self, path):
        self.d = Path(path).read_bytes()

    def __getitem__(self, a):
        return struct.unpack_from('<H', self.d, (a & 0x3FFFFF) * 2)[0]


# ---------------------------------------------------------------- expressions
# Interned tuples. Leaves: ('c',n) ('fp',k) entry SP + k, ('in',reg) ('arg',i)
# ('v',name) ('t',id) load, ('o',id,reg) call result. The rest are operators.

def C(n): return ('c', n & 0xFFFF)
TRUE, FALSE = ('b', True), ('b', False)


def add(a, b):
    if a[0] == 'c': a, b = b, a
    if b[0] == 'c':
        if a[0] == 'c': return C(a[1] + b[1])
        if b[1] == 0: return a
        if a[0] == 'fp':
            k = a[1] + (b[1] - 0x10000 if b[1] & 0x8000 else b[1])
            return ('fp', k)
        if a[0] == '+' and a[2][0] == 'c': return add(a[1], C(a[2][1] + b[1]))
    elif a[0] == '+' and a[2][0] == 'c':
        return add(('+', a[1], b), a[2])
    elif b[0] == '+' and b[2][0] == 'c':
        return add(('+', a, b[1]), b[2])
    elif b[0] == 'fp' and a[0] != 'fp':
        a, b = b, a
    return ('+', a, b)


def sub(a, b):
    if b[0] == 'c': return add(a, C(-b[1]))
    if a == b: return C(0)
    if a[0] == 'fp' and b[0] == 'fp': return C(a[1] - b[1])
    return ('-', a, b)


def neg(a):
    if a[0] == 'c': return C(-a[1])
    return ('-', C(0), a)


def band(a, b):
    if a[0] == 'c': a, b = b, a
    if b[0] == 'c':
        if a[0] == 'c': return C(a[1] & b[1])
        if b[1] == 0: return C(0)
        if b[1] == 0xFFFF: return a
        if a[0] == '&' and a[2][0] == 'c': return band(a[1], C(a[2][1] & b[1]))
    return ('&', a, b)


def bor(a, b):
    if a[0] == 'c': a, b = b, a
    if b[0] == 'c':
        if a[0] == 'c': return C(a[1] | b[1])
        if b[1] == 0: return a
    return ('|', a, b)


def bxor(a, b):
    if a[0] == 'c': a, b = b, a
    if b[0] == 'c':
        if a[0] == 'c': return C(a[1] ^ b[1])
        if b[1] == 0: return a
        if b[1] == 0xFFFF: return ('~', a)
    return ('^', a, b)


def shl(a, n):
    if a[0] == 'c': return C(a[1] << n)
    if a[0] == '<<': n += a[2]; a = a[1]
    return C(0) if n >= 16 else ('<<', a, n)


def shr(a, n):
    if a[0] == 'c': return C(a[1] >> n)
    if a[0] == '>>': n += a[2]; a = a[1]
    return C(0) if n >= 16 else ('>>', a, n)


def asr(a, n):
    if a[0] == 'c': return C((a[1] - 0x10000 if a[1] & 0x8000 else a[1]) >> n)
    if a[0] == 'asr': n = min(15, n + a[2]); a = a[1]
    return ('asr', a, n)


def nonzero(e):
    """mask of the bits that can be set"""
    k = e[0]
    if k == 'c': return e[1]
    if k == '<<': return nonzero(e[1]) << e[2] & 0xFFFF
    if k == '>>': return nonzero(e[1]) >> e[2]
    if k == '&': return nonzero(e[1]) & nonzero(e[2])
    if k in ('|', '^'): return nonzero(e[1]) | nonzero(e[2])
    return 0xFFFF


def mask(e, m):
    """e & m, pushed inwards so parts that cannot matter disappear"""
    nz = nonzero(e)
    if nz & m == 0: return C(0)
    if e[0] == '|': return bor(mask(e[1], m), mask(e[2], m))
    if e[0] == '<<': return shl(mask(e[1], m >> e[2]), e[2])
    if e[0] == '>>': return shr(mask(e[1], m << e[2] & 0xFFFF), e[2])
    if e[0] == '&' and e[2][0] == 'c': return mask(e[1], m & e[2][1])
    return e if nz & ~m == 0 else band(e, C(m))


def eq(a, b):
    if a == b: return TRUE
    if a[0] == 'c' and b[0] == 'c': return ('b', a[1] == b[1])
    return ('==', a, b)


def cmp3(op, a, b):
    if a[0] == 'c' and b[0] == 'c':
        x, y = a[1], b[1]
        if op[0] == 's':
            x = x - 0x10000 if x & 0x8000 else x
            y = y - 0x10000 if y & 0x8000 else y
        return ('b', {'ge': x >= y, 'lt': x < y, 'slt': x < y}[op])
    if op == 'ge' and b == C(0): return TRUE
    return (op, a, b)


def sign(a):
    if a[0] == 'c': return ('b', bool(a[1] & 0x8000))
    return ('slt', a, C(0))


def bnot(x):
    k = x[0]
    if k == 'b': return ('b', not x[1])
    if k == 'not': return x[1]
    pairs = {'==': '!=', '!=': '==', 'ge': 'lt', 'lt': 'ge', 'slt': 'sge', 'sge': 'slt',
             'ule': 'ugt', 'ugt': 'ule', 'sle': 'sgt', 'sgt': 'sle'}
    if k in pairs: return (pairs[k],) + x[1:]
    if k == 'or': return ('and', bnot(x[1]), bnot(x[2]))
    if k == 'and': return ('or', bnot(x[1]), bnot(x[2]))
    return ('not', x)


def disj(z, y):
    """z or y, recognising == with a compare of the same operands."""
    if z == TRUE or y == TRUE: return TRUE
    if z == FALSE: return y
    if y == FALSE: return z
    if z[0] == '==' and z[1:] == y[1:]:
        if y[0] == 'lt': return ('ule',) + z[1:]
        if y[0] == 'slt': return ('sle',) + z[1:]
    return ('or', z, y)


def ds_of(e):
    """Bits 15..10 of a value written to SR."""
    k = e[0]
    if k == 'c': return C(e[1] >> 10)
    if k == 'srval': return e[1]
    if k == '&' and e[2][0] == 'c':
        m = e[2][1] >> 10
        return C(0) if m == 0 else band(ds_of(e[1]), C(m))
    if k == '|': return bor(ds_of(e[1]), ds_of(e[2]))
    if k == '<<' and e[2] == 10: return band(e[1], C(0x3F))
    return shr(e, 10)


def flag_of(e, bit, old):
    """One flag bit of a value written to SR (old: that flag before)."""
    k = e[0]
    if k == 'c': return ('b', bool(e[1] >> bit & 1))
    if k == 'srval': return old
    if k == '&' and e[2][0] == 'c': return flag_of(e[1], bit, old) if e[2][1] >> bit & 1 else FALSE
    if k == '|':
        a, b = flag_of(e[1], bit, old), flag_of(e[2], bit, old)
        return a if b == FALSE else b if a == FALSE else TRUE if TRUE in (a, b) else ('or', a, b)
    if k == '<<' and e[2] > bit: return FALSE
    return bnot(eq(band(e, C(1 << bit)), C(0)))


BOOL = {'b', '==', '!=', 'ge', 'lt', 'slt', 'sge', 'ule', 'ugt', 'sle', 'sgt', 'not', 'and', 'or',
        'cadd', 'csub', 'sadd', 'ssub', 'bv', 'bne'}


def is_bool(e):
    return e[0] in BOOL or (e[0] == 'v' and e[1] in FLAGS)


def kids(e):
    k = e[0]
    if k in ('c', 'fp', 'in', 'arg', 'v', 'vn', 't', 'o', 'b'): return ()
    return tuple(x for x in e[1:] if isinstance(x, tuple))


def sb_right(src, old, n):
    """shift buffer after a right shift by n (1..4)"""
    return mask(src, 15) if n == 4 else mask(bor(shr(old, n), shl(src, 4 - n)), 15)


# ------------------------------------------------------------------- one block
class Block:
    def __init__(self, start):
        self.start = start
        self.insns = []          # addresses
        self.term = None         # filled by evaluation
        self.succ = []


class Function:
    def __init__(self, rom, entry, program):
        self.rom, self.entry, self.p = rom, entry, program
        self.tables = {}         # address of pc = [..] -> list of targets
        self.bases = {}          # address of pc = [..] -> table address
        self.icont = {}          # address of indirect call -> continuation
        self.mem_locals = False
        self.mem_args = False
        self.build()

    # -- control flow graph
    def length(self, a):
        op = self.rom[a]; op0, opa, op1, opn = op >> 12, (op >> 9) & 7, (op >> 6) & 7, (op >> 3) & 7
        if op0 == 15: return 2 if op1 in (1, 2) else 1
        if opa == 7 and op1 < 2: return 1
        return 2 if op1 == 4 and opn in (1, 2, 3) else 1

    def flow(self, a):
        """(kind, targets) where kind is None for a fall-through instruction."""
        op = self.rom[a]; op0, opa, op1, opn = op >> 12, (op >> 9) & 7, (op >> 6) & 7, (op >> 3) & 7
        nx = a + self.length(a); seg = a & 0x3F0000
        if op0 == 15:
            if op1 == 2 and (op & 0xFFC0) == 0xFE80: return 'jmp', [((op & 0x3F) << 16) | self.rom[a + 1]]
            if op1 == 1 and (op & 0xF3C0) == 0xF040: return None, [nx]
            if op1 == 0 and (op & 0xF1F8) == 0xF008: return None, [nx]
            if op1 == 4 and (op & 0xF1F8) == 0xF108: return None, [nx]
            if op1 == 5 and (op & 0xF1FF) in (0xF140, 0xF141, 0xF142, 0xF143, 0xF144, 0xF145, 0xF148, 0xF149, 0xF14C, 0xF14E,
                                              0xF165, 0xF16D, 0xF175, 0xF17D): return None, [nx]
            raise LiftError(f'opcode {op:04X} at {a:06X}')
        if opa == 7 and op1 < 2:
            off = op & 0x3F; t = nx + (off if op1 == 0 else -off)
            if op0 == 14: return 'jmp', [t]
            if op0 == 15: raise LiftError(f'jump {op:04X}')
            return 'cond', [t, nx]
        if op == 0x9A90: return 'ret', []
        if op == 0x9A98:
            if self.entry in INTERRUPTS: return 'ret', []
            raise LiftError('interrupt handler (reti)')
        if op1 == 2:
            if op0 == 9 and opa + opn >= 7:
                if opa == 5 and opn == 2: return 'icall', [self.icont[a]] if a in self.icont else []
                raise LiftError(f'pop range {op:04X} at {a:06X}')
            if op0 not in (9, 13): raise LiftError(f'stack op {op:04X} at {a:06X}')
            return None, [nx]
        if op0 in (5, 7, 14): raise LiftError(f'opcode {op:04X} at {a:06X}')
        if opa == 7 and op0 not in (4, 12, 13):
            if op0 == 9 and op1 == 4 and opn == 1: return 'jmp', [seg | self.rom[a + 1]]
            if op0 == 9 and op1 in (3, 4): return 'switch', list(self.tables.get(a, []))
            raise LiftError(f'pc write {op:04X} at {a:06X}')
        return None, [nx]

    def build(self):
        leaders, seen, work, preds = {self.entry}, set(), [self.entry], defaultdict(set)
        while work:
            a = work.pop()
            while a not in seen:
                if not 0x8000 <= a < 0x300000: raise LiftError(f'code outside the cartridge at {a:06X}')
                seen.add(a)
                if len(seen) > 6000: raise LiftError('too large')
                kind, t = self.flow(a)
                if kind is None: a = t[0]; continue
                for x in t: leaders.add(x); work.append(x)
                break
        # a leader reached by fall-through also starts a block
        self.blocks = {}
        for s in sorted(leaders & seen):
            b = Block(s); a = s
            while True:
                b.insns.append(a); kind, t = self.flow(a)
                if kind is not None: b.kind, b.succ = kind, t; break
                a = t[0]
                if a in leaders: b.kind, b.succ = 'jmp', [a]; break
            self.blocks[s] = b

    # -- symbolic evaluation of one block
    def evaluate(self, b, env):
        env = dict(env); eff = []; rom = self.rom
        get = lambda v: env.get(v, ('v', v))

        def spk():
            s = get('sp')
            if s[0] != 'fp': raise LiftError(f'stack pointer unknown in block {b.start:06X}')
            return s[1]

        def slot(k): return f's{k}'
        # Memory-resident slots: locals (or arguments) whose address escapes.
        # Slot 0 is the saved BP; pushes below the frame stay variables.
        lo = self.local_low

        def in_memory(k):
            if k >= 3: return self.mem_args
            return self.mem_locals and lo is not None and lo <= k < 0

        def load(addr, far=None):
            if far is None:
                if addr[0] == 'fp' and not in_memory(addr[1]):
                    k = addr[1]
                    if k in (1, 2): raise LiftError('reads its own return address')
                    return get(slot(k))
                if addr == C(DSREG): return band(get('ds'), C(0x3F)) if get('ds')[0] == 'c' else get('ds')
            eff.append(['load', addr, far]); return ('t', b.start, len(eff) - 1)

        def store(addr, val):
            if addr[0] == 'fp' and not in_memory(addr[1]):
                k = addr[1]
                if k in (1, 2): raise LiftError('overwrites its own return address')
                env[slot(k)] = val; return
            if addr == C(DSREG): env['ds'] = band(val, C(0x3F))
            eff.append(['store', addr, val])

        def flags_nz(x):
            env['fN'] = sign(x); env['fZ'] = eq(x, C(0))

        term = None
        for a in b.insns:
            op = rom[a]; op0, opa, op1, opn, opb = op >> 12, (op >> 9) & 7, (op >> 6) & 7, (op >> 3) & 7, op & 7
            if op0 == 15:
                if op1 in (0, 4):
                    x, y = get(REG[opa]), get(REG[opb])
                    if x[0] == 'c' and y[0] == 'c' and op1 == 4:
                        sx = x[1] - (x[1] >> 15 << 16); sy = y[1] - (y[1] >> 15 << 16); v = sx * sy
                        env['r3'], env['r4'] = C(v), C(v >> 16)
                    else:
                        if x[0] == 'c': lo_ = ('*', y, x)
                        else: lo_ = ('*', x, y)
                        env['r3'] = lo_; env['r4'] = ('mulhus' if op1 == 0 else 'mulhss', x, y)
                elif op1 == 1:
                    self.do_call(b, a, ((op & 0x3F) << 16) | rom[a + 1], env, eff, get, spk, slot)
                elif op1 == 5 and (op & 0xF1FF) < 0xF150 and op & 0xF not in (4, 5): eff.append(['irq', op & 0xF])
                continue
            if opa == 7 and op1 < 2:
                N, Z, S, Cy = (get(f) for f in FLAGS)
                if op0 == 14: continue
                cond = [lambda: bnot(Cy), lambda: Cy, lambda: bnot(S), lambda: S, lambda: bnot(Z), lambda: Z,
                        lambda: bnot(N), lambda: N, lambda: disj(Z, bnot(Cy)), lambda: bnot(disj(Z, bnot(Cy))),
                        lambda: disj(Z, S), lambda: bnot(disj(Z, S)), lambda: bnot(('bne', N, S)),
                        lambda: ('bne', N, S)][op0]()
                term = ('cond', cond); continue
            if op in (0x9A90, 0x9A98):
                if get('sp') != ('fp', 0): raise LiftError(f'return with unbalanced stack at {a:06X}')
                term = ('ret',); continue
            if op1 == 2:
                rb = REG[opb]
                if op0 == 13:
                    for i in range(opn):
                        r = REG[opa - i]
                        v = ('srval', get('ds')) if r == 'sr' else get(r)
                        store(get(rb), v); env[rb] = add(get(rb), C(-1))
                    continue
                if opa == 5 and opn == 2:      # pop sr..pc from a pointer: far call through a slot
                    self.do_icall(b, a, get(rb), env, eff, get, spk, slot); term = ('jmp',); continue
                for i in range(opn):
                    r = REG[opa + 1 + i]
                    env[rb] = add(get(rb), C(1)); v = load(get(rb))
                    if r == 'sr': raise LiftError('pops SR')
                    env[r] = v
                continue
            ra = REG[opa]; rb = REG[opb]
            val = lambda r: ('srval', get('ds')) if r == 'sr' else get(r)
            is_store = op0 == 13
            x = val(ra) if ra != 'pc' else C(0); y = None; dest = None; addr = None
            if op1 == 0:
                addr = add(get('bp'), C(op & 0x3F))
                if not is_store: y = load(addr)
            elif op1 == 1: y = C(op & 0x3F)
            elif op1 == 3:
                far = opn & 4; mode = opn & 3

                def bump(d):
                    before = get(rb); env[rb] = add(before, C(d))
                    if far:
                        if d > 0: wrap = eq(before, C(0xFFFF))
                        else: wrap = eq(before, C(0))
                        if wrap != FALSE:
                            env['ds'] = ('dsstep', get('ds'), wrap, d)
                if mode == 3: bump(1)
                addr = get(rb); seg = get('ds') if far else None
                if rb == 'sr': raise LiftError('SR as a pointer')
                if not is_store: y = load(addr, seg)
                # the store happens before the post-increment is visible
                if is_store and far: eff.append(['store', addr, x, seg])
                elif is_store: store(addr, x)
                if mode == 1: bump(-1)
                if mode == 2: bump(1)
                if is_store: continue
            elif op1 == 4:
                if opn == 0: y = val(rb)
                elif opn == 1: x = val(rb); y = C(rom[a + 1])
                elif opn == 2:
                    x = val(rb); addr = C(rom[a + 1])
                    if not is_store: y = load(addr)
                elif opn == 3:
                    y = x; x = val(rb); dest = C(rom[a + 1])
                    if is_store: store(dest, x); continue
                else: y = asr(val(rb), opn - 3); env['sb'] = sb_right(val(rb), get('sb'), opn - 3)
            elif op1 in (5, 6):
                src = val(rb); old = get('sb'); right = opn & 4; n = opn - 3 if right else opn + 1
                if op1 == 5: y = shr(src, n) if right else shl(src, n)
                elif right: y = bor(shr(src, n), mask(shl(old, 16 - n), 0xFFFF))
                else: y = bor(shl(src, n), mask(shr(old, 4 - n), (1 << n) - 1))
                env['sb'] = sb_right(src, old, n) if right else mask(bor(shl(old, n), shr(src, 16 - n)), 15)
            elif op1 == 7:
                addr = C(op & 0x3F)
                if not is_store: y = load(addr)
            if is_store: store(addr, x); continue
            fl = ra != 'pc'; old_flags = {f: get(f) for f in FLAGS}
            if op0 in (0, 1):
                cin = get('fC') if op0 == 1 else FALSE
                r = add(x, y) if op0 == 0 else ('adc', x, y, cin) if cin not in (TRUE, FALSE) else add(add(x, y), C(1 if cin == TRUE else 0))
                if fl:
                    flags_nz(r); env['fC'] = ('cadd', x, y, cin); env['fS'] = ('sadd', x, y, cin)
            elif op0 in (2, 3, 4):
                cin = get('fC') if op0 == 3 else TRUE
                if cin == TRUE:
                    r = sub(x, y)
                    env['fC'] = cmp3('ge', x, y); env['fS'] = cmp3('slt', x, y)
                    env['fN'] = sign(r); env['fZ'] = eq(x, y)
                else:
                    r = ('sbc', x, y, cin)
                    flags_nz(r); env['fC'] = ('csub', x, y, cin); env['fS'] = ('ssub', x, y, cin)
                if op0 == 4: continue
            else:
                r = {6: lambda: neg(y), 8: lambda: bxor(x, y), 9: lambda: y, 10: lambda: bor(x, y),
                     11: lambda: band(x, y), 12: lambda: band(x, y)}[op0]()
                if fl: flags_nz(r)
                if op0 == 12: continue
            if dest is not None: store(dest, r); continue
            if ra == 'pc':
                if op1 == 4 and opn == 1: term = ('jmp',); continue
                term = ('switch', r, addr, a); continue
            if ra == 'sr':
                env['ds'] = ds_of(r)
                for f, bit in zip(FLAGS, (9, 8, 7, 6)): env[f] = flag_of(r, bit, old_flags[f])
                continue
            env[ra] = r
        if term is None: term = ('jmp',)
        if b.kind == 'jmp': term = ('jmp',)
        return env, eff, term

    def pass_words(self, target):
        return self.p.params(target)

    def do_call(self, b, a, target, env, eff, get, spk, slot):
        k = spk(); n = self.pass_words(target)
        args = [get(slot(k + 1 + i)) if not (self.mem_args and k + 1 + i >= 3) else ('fpw', k + 1 + i) for i in range(n)]
        info = self.p.info(target)
        regs = {r: get(r) for r in info['regs']}
        eff.append(['call', target, args, regs, get('ds'), k, 0])
        eff[-1][6] = self.fresh(b, a, env, k)
        i = len(eff) - 1
        for r in ('r1', 'r2', 'r3', 'r4', 'bp'):
            if r not in info['keeps']: env[r] = ('o', b.start, i, r)
        env['sb'] = ('v', 'sb!')

    def fresh(self, b, a, env, k):
        """words pushed for the call at a: those stored since the previous call,
        also in the blocks before (the fewest, where several paths meet).
        Words a later `sp += n` took off again do not count."""
        from heapq import heappop, heappush

        def walk(insns, n, popped):
            """backwards; (words, words popped later, reached a call)"""
            for x in reversed(insns):
                op = self.rom[x]
                if op >> 12 == 15 and (op >> 6) & 7 == 1: return n, popped, True
                if op >> 12 == 13 and op & 7 == 0 and (op >> 6) & 7 == 2: c = (op >> 3) & 7
                elif op & 0xF1FF == 0xD0C8: c = 1
                else:
                    if op & 0xFFC0 == 0x0040: popped += op & 0x3F
                    continue
                gone = min(popped, c); popped -= gone; n += c - gone
            return n, popped, False
        n, popped, done = walk(b.insns[:b.insns.index(a)], 0, 0)
        heap, seen = [(n, b.start, popped, done)], set()
        while heap:                                    # fewest words first
            n, at, popped, done = heappop(heap)
            before = [] if done or at == self.entry else [p for p in self.blocks.values() if at in p.succ and p.start != at]
            if not before or any(p.kind == 'icall' for p in before): return n
            if (at, popped) in seen: continue
            seen.add((at, popped))
            for p in before:
                m, q, done = walk(p.insns, n, popped); heappush(heap, (m, p.start, q, done))
        return n

    def do_icall(self, b, a, ptr, env, eff, get, spk, slot):
        k = spk()                       # [k+1] = SR, [k+2] = return PC
        cont = get(slot(k + 2))
        if cont[0] != 'c' or get(slot(k + 1))[0] != 'srval': raise LiftError(f'pop sr..pc at {a:06X}')
        self.icont[a] = (a & 0x3F0000) | cont[1]
        # words the continuation drops: the next `sp += #n`, bounded by the pushes
        c = self.icont[a]; n = 0
        for _ in range(6):
            op = self.rom[c]
            if (op & 0xFFC0) == 0x0040: n = op & 0x3F; break
            c += self.length(c)
        low = self.local_low if self.local_low is not None else 0
        n = min(n, max(0, low - 3 - k), max(0, self.fresh(b, a, env, k) - 2))
        args = [get(slot(k + 3 + i)) for i in range(n)]
        eff.append(['icall', add(ptr, C(1)), args, {}, get('ds'), k, None]); i = len(eff) - 1
        env['sp'] = ('fp', k + 2)
        for r in ('r1', 'r2', 'r3', 'r4'): env[r] = ('o', b.start, i, r)
        env['sb'] = ('v', 'sb!')

    # -- whole function
    def entry_env(self):
        env = {r: ('in', r) for r in ('r1', 'r2', 'r3', 'r4', 'bp')}
        env['sp'] = ('fp', 0); env['ds'] = ('in', 'ds'); env['sb'] = ('v', 'sb0')
        for f in FLAGS: env[f] = ('v', 'flag0')
        for i in range(16): env[f's{3 + i}'] = ('arg', i)
        return env

    CONSTANT = ('c', 'fp', 'in', 'arg')

    def solve(self):
        """Constant / frame-address propagation; finds jump tables as it goes."""
        for _ in range(60):
            try:
                self.propagate(); return
            except Rebuild:
                self.build()
        raise LiftError('control flow does not settle')

    def find_local_low(self):
        # prologue: push bp; sp -= n (or sp = sp - n); bp = sp + 1
        rom, a, k = self.rom, self.entry, 0
        self.local_low = None; self.frame_bp = None
        for _ in range(8):
            op = rom[a]
            if op == 0x0B08 and rom[a + 1] == 1: self.local_low = k + 1; self.frame_bp = k + 1; return
            if (op & 0xFFC0) == 0x2040: k -= op & 0x3F
            elif op == 0x2108: k -= rom[a + 1]
            elif op >> 12 == 13 and (op >> 6) & 7 == 2 and op & 7 == 0: k -= (op >> 3) & 7
            else: return
            a += self.length(a)

    def propagate(self):
        self.find_local_low()
        base = {'sp', 'ds', 'sb', 'bp', 'r1', 'r2', 'r3', 'r4', *FLAGS}
        ins = {self.entry: self.entry_env()}
        self.synthetic = any(self.entry in b.succ for b in self.blocks.values())
        work = [self.entry]; out = {}; count = defaultdict(int)
        while work:
            s = work.pop(0); b = self.blocks[s]; count[s] += 1
            if count[s] > 400: raise LiftError('propagation does not settle')
            env, eff, term = self.evaluate(b, ins[s])
            if term[0] == 'switch' and term[3] not in self.tables:
                self.read_table(b, term, ins[s]); raise Rebuild()
            for x in b.insns:
                if x in self.icont and not b.succ: raise Rebuild()
            out[s] = (env, eff, term)
            keep = {v: e for v, e in env.items() if e[0] in self.CONSTANT}
            for t in b.succ:
                if t not in ins:
                    new = {v: keep.get(v, ('v', v)) for v in env}
                else:
                    old = ins[t]; new = {}
                    for v in set(old) | set(env):
                        o = old.get(v, ('v', v)); n = keep.get(v, ('v', v))
                        new[v] = o if o == n else ('v', v)
                if ins.get(t) != new:
                    ins[t] = new
                    if t not in work: work.append(t)
        self.ins = ins; self.out = {s: self.evaluate(self.blocks[s], ins[s]) for s in ins}
        self.blocks = {s: b for s, b in self.blocks.items() if s in ins}

    def read_table(self, b, term, env_in):
        _, _, addr, a = term
        if addr is None: raise LiftError(f'computed jump at {a:06X}')
        base = None; e = addr
        if e[0] == '+' and e[2][0] == 'c': base = e[2][1]
        if base is None or base < 0x8000: raise LiftError(f'jump table address at {a:06X}')
        seg = a & 0x3F0000
        limit = nonzero(e[1])         # an index masked to a few bits
        # bound: the nearest preceding compare with an immediate
        bound = limit if limit < 64 else None; x = a
        for back in range(1, 14):
            if bound is not None: break
            for op_at in (a - back,):
                op = self.rom[op_at]
                if (op >> 12) == 4 and ((op >> 9) & 7) in (1, 2, 3, 4):
                    m = (op >> 6) & 7
                    if m == 1: bound = op & 0x3F
                    elif m == 4 and (op >> 3) & 7 == 1: bound = self.rom[op_at + 1]
            if bound is not None: break
        if bound is None or bound > 300: raise LiftError(f'jump table bound at {a:06X}')
        t = [seg | self.rom[base + i] for i in range(bound + 1)]
        if any(abs(x - self.entry) > 0x2000 for x in t): raise LiftError(f'jump table targets at {a:06X}')
        self.tables[a] = t; self.bases[a] = base

    # address-taken analysis: does a frame address remain as a value?
    def escapes(self, live):
        loc = args = False

        def walk(e):
            nonlocal loc, args
            if e[0] == 'fp':
                if e[1] >= 3: args = True
                else: loc = True
            for x in kids(e): walk(x)
        for e in self.roots(live, values_only=True): walk(e)
        # A callee given the frame in BP reads this function's arguments (and
        # locals) through it: they have to be in memory.
        for env, eff, term in self.out.values():
            for e in eff:
                if e[0] == 'call' and e[3].get('bp', ('',))[0] == 'fp':
                    args = True
                    if e[3]['bp'][1] < 0: loc = True
        return loc, args

    def used_vars(self):
        """Backward liveness over the evaluated blocks."""
        self.demand = self.p.demand(self.entry)
        keeps = {'r1', 'r2', 'r3', 'r4', 'bp'}
        rets = [o[0] for o in self.out.values() if o[2][0] == 'ret']
        for env in rets:
            keeps = {r for r in keeps if env[r] == ('in', r)}
        self.keeps = keeps if rets else {'bp'}
        live_out = defaultdict(set); changed = True
        order = list(self.out)
        live_in = {s: set() for s in order}
        while changed:
            changed = False
            for s in reversed(order):
                lo = set()
                for t in self.blocks[s].succ:
                    if t in live_in: lo |= {v for v in live_in[t]}
                li = self.block_uses(s, lo)
                if lo != live_out[s] or li != live_in[s]:
                    live_out[s], live_in[s] = lo, li; changed = True
        self.live_out, self.live_in = live_out, live_in

    def block_roots(self, s, live):
        env, eff, term = self.out[s]
        roots = []
        for i, e in enumerate(eff):
            if e[0] == 'store': roots += [(i, x) for x in e[1:]]
            elif e[0] == 'call':
                for x in e[2]: roots.append((i, x))
                for x in e[3].values(): roots.append((i, x))
                if e[4] != ('in', 'ds'): roots.append((i, e[4]))
            elif e[0] == 'icall':
                roots.append((i, e[1]))
                for x in e[2]: roots.append((i, x))
                if e[4] != ('in', 'ds'): roots.append((i, e[4]))
        n = len(eff)
        for v in sorted(live):
            x = env.get(v, ('v', v))
            if x != ('v', v): roots.append((n, x))
        if term[0] == 'cond': roots.append((n + 1, term[1]))
        elif term[0] == 'switch': roots.append((n + 1, term[2]))
        elif term[0] == 'ret':
            for r in sorted(self.demand):
                if r not in self.keeps: roots.append((n + 1, env[r]))
        return roots

    def block_uses(self, s, live):
        env, eff, term = self.out[s]; used = set(); seen = set()

        def walk(e):
            if e in seen: return
            seen.add(e)
            if e[0] == 'v': used.add(e[1])
            elif e[0] == 't':
                ld = eff[e[2]]; walk(ld[1])
                if ld[2] is not None: walk(ld[2])
            for x in kids(e): walk(x)
        for _, e in self.block_roots(s, live): walk(e)
        for v in live:
            if env.get(v, ('v', v)) == ('v', v): used.add(v)
        return used

    def roots(self, live, values_only=False):
        for s in self.out:
            env, eff, term = self.out[s]
            loads = set()

            def scan(e):
                if e[0] == 't' and e not in loads:
                    loads.add(e); scan(eff[e[2]][1])
                for x in kids(e): scan(x)
            rs = [e for _, e in self.block_roots(s, self.live_out[s])]
            for e in rs: scan(e)
            for i, e in enumerate(eff):
                if e[0] == 'store' and e[1][0] == 'fp': rs = [x for x in rs if x is not e[1]]
            # frame addresses stored under a live variable whose every use is resolved are
            # constants and never appear; what is left really escapes
            yield from rs
            for t in loads:
                ad = eff[t[2]][1]
                if ad[0] != 'fp': yield ad

    def analyse(self):
        self.mem_locals = self.mem_args = False
        for _ in range(4):
            self.solve(); self.used_vars()
            loc, arg = self.escapes(None)
            if (loc and not self.mem_locals) or (arg and not self.mem_args):
                self.mem_locals |= loc; self.mem_args |= arg
                if loc and self.local_low is None: raise LiftError('address of a stack word without a frame')
                continue
            break
        self.summary()

    def summary(self):
        regs, params, dsin = set(), 0, False
        undefined = set()

        def walk(e, eff, seen):
            nonlocal params, dsin
            if e in seen: return
            seen.add(e)
            if e[0] == 'in':
                if e[1] == 'ds': dsin = True
                else: regs.add(e[1])
            elif e[0] == 'arg': params = max(params, e[1] + 1)
            elif e[0] == 'v' and e[1] in ('sb!', 'sb0', 'srflag', 'flag0', 'sb?'): undefined.add(e[1])
            elif e[0] == 'fpw': params = max(params, e[1] - 2)
            elif e[0] == 't':
                ld = eff[e[2]]
                if ld[1][0] == 'fp' and ld[1][1] >= 3: params = max(params, ld[1][1] - 2)
                walk(ld[1], eff, seen)
                if ld[2] is not None: walk(ld[2], eff, seen)
            elif e[0] == 'fp' and e[1] >= 3: params = max(params, e[1] - 2)
            for x in kids(e): walk(x, eff, seen)
        for s in self.out:
            env, eff, term = self.out[s]; seen = set()
            for _, e in self.block_roots(s, self.live_out[s]): walk(e, eff, seen)
            for e in eff:
                if e[0] in ('call', 'icall') and e[4] == ('in', 'ds'): pass
        self.undefined = undefined
        if self.mem_args: params = max(params, self.p.pushed.get(self.entry, 0))
        self.params, self.regs, self.uses_ds = params, regs, dsin

    def uses_of_results(self):
        """registers of each callee's result that this function uses"""
        use = defaultdict(set)
        for s in self.out:
            env, eff, term = self.out[s]; seen = set()

            def walk(e):
                if e in seen: return
                seen.add(e)
                if e[0] == 'o':
                    c = eff[e[2]] if e[1] == s else None
                    if c and c[0] == 'call': use[c[1]].add(e[3])
                elif e[0] == 't':
                    walk(eff[e[2]][1])
                for x in kids(e): walk(x)
            for _, e in self.block_roots(s, self.live_out[s]): walk(e)
        return use

    def pushes(self):
        """fewest words on the stack at any call of each callee: a bound on the
        arguments of a callee that takes the address of one"""
        n = {}
        for s in self.out:
            env, eff, term = self.out[s]
            low = self.local_low if self.local_low is not None else 0
            for e in eff:
                if e[0] == 'call': n[e[1]] = min(n.get(e[1], 12), max(0, e[6]))
        return n


class Rebuild(Exception):
    pass


# --------------------------------------------------------------------- program
class Program:
    def __init__(self, rom, entries, signatures):
        self.rom, self.sigs = rom, signatures
        self.fn, self.failed = {}, {}
        self.pushed, self.demands, self.infos = {}, defaultdict(set), {}
        self.entries = entries
        self.called = set()

    def info(self, t):
        return self.infos.get(t, {'params': EXTERNAL.get(t, 0), 'regs': (), 'keeps': frozenset({'bp'})})

    def params(self, t): return self.info(t)['params']

    def demand(self, t):
        d = set(self.demands.get(t, ()))
        if t not in self.called:           # reached only through pointers
            s = self.sigs.get(t)
            if s and s[0]: d |= {'r1'} | ({'r2'} if s[1] else set())
        return d

    def run(self, log):
        for e in self.entries:
            try: self.fn[e] = Function(self.rom, e, self)
            except LiftError as x: self.failed[e] = str(x)
        for round_ in range(24):
            infos, demands, pushed = {}, defaultdict(set), {}
            for e in list(self.fn):
                f = self.fn[e]
                try: f.analyse()
                except LiftError as x:
                    self.failed[e] = str(x); del self.fn[e]; continue
                infos[e] = {'params': f.params, 'regs': tuple(sorted(f.regs)), 'keeps': frozenset(f.keeps)}
                for t, r in f.uses_of_results().items(): demands[t] |= r
                for t, n in f.pushes().items(): pushed[t] = min(pushed.get(t, 12), n)
            called = set(pushed)
            state = (infos, dict(demands), pushed, called)
            same = state == (self.infos, dict(self.demands), self.pushed, self.called)
            self.infos, self.demands, self.pushed, self.called = infos, demands, pushed, called
            print(f'round {round_}: {len(self.fn)} functions, {len(self.failed)} not lifted', file=log)
            if same: break


HEADER = """// Generated by tools/lift from the cartridge image; do not edit.
// Each function is compared with the cartridge code by
// tests/differential/lifted_functions_diff.
#include <care/lifted/Cpu.hpp>

namespace care::lifted {
"""


def main():
    import emit
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('rom'); ap.add_argument('entries', help='signatures.tsv: entry, returns, params, registers, type')
    ap.add_argument('out', type=Path); ap.add_argument('--report', type=Path)
    ap.add_argument('--rust', type=Path, help='also write the Rust version (enhanced-rust/crates/lifted/src)')
    o = ap.parse_args()
    sigs = {}
    for l in open(o.entries, encoding='utf-8'):
        if l.startswith('0x'):
            f = l.rstrip('\n').split('\t')
            sigs[int(f[0], 16)] = (f[1] != '0', f[4] in ('undefined4', 'long', 'ulong', 'dword'))
    p = Program(Rom(o.rom), sorted(set(sigs) | set(INTERRUPTS)), sigs); p.run(sys.stderr)
    text = {}
    for e, f in p.fn.items():
        try: text[e] = emit.Emitter(f).function()
        except LiftError as x: p.failed[e] = str(x)
    if o.rust:
        import emit_rust
        rust = {}
        for e in text:
            r = emit_rust.RustEmitter(p.fn[e]); code = r.function(); rust[e] = (code, r.is_async)
        emit_rust.write(o.rust, rust)
    o.out.mkdir(parents=True, exist_ok=True)
    for old in o.out.glob('*.cpp'): old.unlink()
    files = defaultdict(list)
    for e in sorted(text): files[e >> 12].append(e)
    for k, es in files.items():
        (o.out / f'rom_{k:02X}000.cpp').write_text(
            HEADER + '\n'.join(f'\n// 0x{e:06X}\n{text[e]}' for e in es) + '\n} // namespace care::lifted\n', encoding='utf-8')
    bits = lambda rs: sum(1 << ('r1', 'r2', 'r3', 'r4', 'bp').index(r) for r in rs)
    t = [HEADER.rstrip('\n'), '#include <iterator>'] if False else [HEADER]
    for e in sorted(text): t.append(f'Regs fn_{e:06X}(Cpu&, Args, Regs);')
    t.append('namespace {\nconst Entry entries[] = {\n    // address, function, stack arguments, registers in / results used / preserved, frame words in RAM, arguments in RAM')
    for e in sorted(text):
        f = p.fn[e]
        outs = [r for r in f.demand if r not in f.keeps]
        t.append(f'    {{0x{e:06X}, &fn_{e:06X}, {f.params}, 0x{bits(f.regs):02X}, 0x{bits(outs):02X}, 0x{bits(f.keeps):02X}, '
                 f'{-(f.local_low or 0) if f.mem_locals else 0}, {"true" if f.mem_args else "false"}}},')
    t.append('};\n}\nstd::span<const Entry> functions() noexcept { return entries; }\n} // namespace care::lifted\n')
    (o.out / 'table.cpp').write_text('\n'.join(t), encoding='utf-8')
    if o.report:
        o.report.write_text('# generated by tools/lift: functions the lifter does not translate\naddress\treason\n' +
                            ''.join(f'0x{e:06X}\t{r}\n' for e, r in sorted(p.failed.items())), encoding='utf-8')
    print(f'{len(text)} functions lifted, {len(p.failed)} not', file=sys.stderr)


if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).parent))
    import unsp_lift            # one module identity for the exceptions emit raises
    unsp_lift.main()

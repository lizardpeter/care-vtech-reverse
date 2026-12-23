"""Rust output for unsp_lift, for enhanced-rust/crates/lifted.

The same blocks as the C++ (emit.Emitter), printed for the `W` word type,
whose arithmetic wraps at 16 bits by itself. Rust has no goto: a jump to code
placed after a region is a `break` out of a labelled block around that region,
and a function whose control flow cannot be nested at all becomes a loop over
a `match` of its blocks. A function that calls or waits is `async`, so that
the game can stop at the end of a frame wherever it happens to be.
"""
from __future__ import annotations
from collections import defaultdict
from emit import Emitter, IND, lit
from unsp_lift import C, FLAGS, LiftError, bnot, kids


class RustEmitter(Emitter):
    zero = 'W(0)'

    def let(self, type_, n, text): return f'let {n} = {text};'
    def set_ds(self, text): return f'm.set_ds({text});'
    def call(self, target, args, rs):
        a = f"[{', '.join(args)}]"
        return f'm.call(0x{target:06X}, {a}).await' if rs is None else f"m.call_with(regs([{', '.join(rs)}]), 0x{target:06X}, {a}).await"
    def call_slot(self, slot, args): return f"m.call_slot({slot}, [{', '.join(args)}]).await"
    def ret(self, rs): return f"return regs([{', '.join(rs)}]);" if rs else 'return Regs::default();'
    @staticmethod
    def has_const(c): return any(isinstance(l, str) and l.startswith('let ') for l in c)

    # Precedence, loosest first: 0.5 ||, 0.6 &&, 0.8 comparisons, 1 |, 2 ^,
    # 3 &, 5 shifts, 6 + -, 7 *, 8 unary, 10 atoms. Every word is a W, so
    # every value is already within 16 bits.
    def W(self, e, names): return self.any(e, names, 9)

    def rhs(self, e, names, prec):
        """right operand of a W operator: a bare literal will do"""
        return lit(e[1]) if e[0] == 'c' and e not in names else self.any(e, names, prec)

    def p(self, e, names):
        if e in names: return names[e], 10, True
        k = e[0]; P = lambda text, prec: (text, prec, True)
        if k == 'c': return P(f'W({lit(e[1])})', 10)
        if k == 'b': return P('true' if e[1] else 'false', 10)
        if k == 'fp': return P(f'fp + {e[1]}' if e[1] > 0 else f'fp - {-e[1]}' if e[1] else 'fp', 6 if e[1] else 10)
        if k == 'arg': return P(f'a[{e[1]}]', 10)
        if k == 'in': return P(('m.ds()' if e[1] == 'ds' and not self.f_changes_ds else 'ds0' if e[1] == 'ds' else f'i.{e[1]}'), 10)
        if k in ('v', 'vn'): return P(self.var(e[1]), 10)
        if k == 't':
            ld = self.eff[e[2]]
            if ld[2] is not None: return P(f'm.far({self.top(ld[2], names)}, {self.top(ld[1], names)})', 10)
            return P(f'm.at({self.top(ld[1], names)})', 10)
        if k == 'o': raise LiftError('call result out of order')
        if k == '+':
            terms = []

            def flat(x):
                if x[0] == '+' and x not in names: flat(x[1]); flat(x[2])
                else: terms.append(x)
            flat(e); s = self.any(terms[0], names, 6)
            for t in terms[1:]:
                if t[0] == 'c' and t[1] >= 0xFF00: s += f' - {lit(0x10000 - t[1])}'
                else: s += ' + ' + self.rhs(t, names, 7)
            return P(s, 6)
        if k == '-':
            if e[1] == C(0): return P('-' + self.any(e[2], names, 9), 8)
            return P(f'{self.any(e[1], names, 6)} - {self.rhs(e[2], names, 7)}', 6)
        if k == '*': return P(f'{self.any(e[1], names, 7)} * {self.rhs(e[2], names, 8)}', 7)
        if k in ('mulhus', 'mulhss'): return P(f'{k[:3]}_high_{k[4:]}({self.top(e[1], names)}, {self.top(e[2], names)})', 10)
        if k == '~': return P('!' + self.any(e[1], names, 9), 8)
        if k in ('<<', '>>'): return P(f'{self.any(e[1], names, 6)} {k} {e[2]}', 5)
        if k == 'asr': return P(f'{self.any(e[1], names, 9)}.asr({e[2]})', 10)
        if k in '&|^':
            ps = {'&': 3, '^': 2, '|': 1}[k]

            def side(x, right):
                text, prec, _ = self.p(x, names)
                if right and x[0] == 'c' and x not in names: return lit(x[1])
                return text if prec >= 8 or prec == ps and k != '^' else f'({text})'
            return P(f'{side(e[1], False)} {k} {side(e[2], True)}', ps)
        if k == 'adc': return P(f'{self.any(e[1], names, 6)} + {self.rhs(e[2], names, 7)} + bit({self.top(e[3], names)})', 6)
        if k == 'sbc': return P(f'{self.any(e[1], names, 6)} - {self.rhs(e[2], names, 7)} - bit({self.top(bnot(e[3]), names)})', 6)
        if k in ('cadd', 'csub', 'sadd', 'ssub'):
            fn = {'cadd': 'carry_add', 'csub': 'carry_sub', 'sadd': 'less_add', 'ssub': 'less_sub'}[k]
            return P(f'{fn}({self.top(e[1], names)}, {self.top(e[2], names)}, {self.top(e[3], names)})', 10)
        if k == 'srval': raise LiftError('stores SR')
        if k == 'dsstep': return P(f'ds_step({self.top(e[1], names)}, {self.top(e[2], names)}, {e[3]})', 10)
        ops = {'==': '==', '!=': '!=', 'ge': '>=', 'lt': '<', 'ule': '<=', 'ugt': '>'}
        if k in ops: return P(f'{self.any(e[1], names, 5)} {ops[k]} {self.rhs(e[2], names, 5)}', 0.8)
        ops = {'slt': '<', 'sge': '>=', 'sle': '<=', 'sgt': '>'}
        if k in ops:
            q = lambda x: str(x[1] - 0x10000 if x[1] & 0x8000 else x[1]) if x[0] == 'c' else f'{self.any(x, names, 9)}.s()'
            return P(f'{q(e[1])} {ops[k]} {q(e[2])}', 0.8)
        if k == 'not': return P('!' + self.any(e[1], names, 9), 8)
        if k == 'and': return P(f'{self.any(e[1], names, 0.6)} && {self.any(e[2], names, 0.6)}', 0.6)
        if k == 'or': return P(f'{self.any(e[1], names, 0.5)} || {self.any(e[2], names, 0.5)}', 0.5)
        if k == 'bne': return P(f'{self.any(e[1], names, 9)} != {self.any(e[2], names, 9)}', 0.8)
        raise LiftError(f'cannot print {k}')

    def assign(self, n, v, e, names):
        if e not in names and e[0] == '+' and e[1] == ('v', v) and e[2][0] == 'c':
            k = e[2][1]
            return f'{n} -= {lit(0x10000 - k)};' if k >= 0xFF00 else f'{n} += {lit(k)};'
        return f'{n} = {self.top(e, names)};'

    def switch_base(self, tail, names):
        from unsp_lift import add
        if tail in names: return f'({names[tail]} - {lit(self.f.bases[self.switch_at])}).0'
        return self.any(add(tail, C(-self.f.bases[self.switch_at])), names, 9) + '.0'

    # ----------------------------------------------------------- structuring
    # ctx: the block control falls into after this code (None: nothing). A
    # jump there needs no code; any other jump names the loop or block it
    # leaves or repeats.
    def jump(self, z, nxt):
        if z == nxt: return []
        if z in self.open: self.labels.add(('L', z)); return [f"continue 'l_{z:06X};"]
        for h, after in self.open.items():
            if after == z: self.labels.add(('L', h)); return [f"break 'l_{h:06X};"]
        if z in self.placed: self.labels.add(('B', z)); return [f"break 'b_{z:06X};"]
        return self.node(z, nxt)

    def node(self, x, nxt):
        if x in self.loops and x not in self.open:
            exits = self.follow.get(('exit', x), [])
            self.open[x] = exits[0] if exits else nxt
            body = self.seq(x, x)
            del self.open[x]
            return self.placed_after(self.loop(body, x), exits, nxt)
        return self.seq(x, nxt)

    def loop(self, body, x):
        ind = lambda b: [IND + l for l in b]
        t = getattr(body[0], 'test', None) if body else None
        leave = f"break 'l_{x:06X};"
        if t and t[2] == leave:
            head = f'while {t[1]} {{'
            rest = body[1:] or ['m.spin().await;']
        else: head, rest = 'loop {', body
        name = f"'l_{x:06X}"
        if any(f'{name};' in l for l in rest): head = f'{name}: {head}'
        return [head] + ind(rest) + ['}']

    def placed_after(self, code, nodes, nxt):
        """code, then each of nodes in order; jumps to a node leave a block
        around everything before it"""
        for i, n in enumerate(nodes):
            follow = nodes[i + 1] if i + 1 < len(nodes) else nxt
            if any(f"break 'b_{n:06X};" in l for l in code):
                code = [f"'b_{n:06X}: {{"] + [IND + l for l in code] + ['}']
            code = code + self.node(n, follow)
        return code

    def seq(self, x, nxt):
        from emit import Line
        merges = self.follow.get(('merge', x), [])
        inner = merges[0] if merges else nxt
        lines, term, _ = self.blocks[x]
        out = list(lines)
        if term[0] == 'ret': out.append(term[1])
        elif term[0] == 'jmp' or len(self.succ[x]) == 1: out += self.jump(self.succ[x][0], inner)
        elif term[0] == 'cond':
            t, e = self.jump(self.succ[x][0], inner), self.jump(self.succ[x][1], inner)
            yes, no = term[1]
            ends = lambda c: bool(c) and c[-1].startswith(('return', 'continue', 'break'))
            if not t: t, e, yes, no = e, t, no, yes
            if e and ends(e) and (not ends(t) or len(e) < len(t)): t, e, yes, no = e, t, no, yes
            if t:
                if len(t) == 1 and ends(t):
                    l = Line(f'if {yes} {{ {t[0]} }}'); l.test = (yes, no, t[0]); out.append(l)
                    out += e
                else:
                    out.append(f'if {yes} {{'); out += [IND + l for l in t]
                    if e and not ends(t): out.append('} else {'); out += [IND + l for l in e] + ['}']
                    else: out += ['}'] + e
        elif term[0] == 'switch':
            groups = {}
            for i, z in enumerate(self.succ[x]): groups.setdefault(z, []).append(i)
            out.append(f'match {term[2]} {{')
            for z, idx in groups.items():
                out.append(IND + ' | '.join(map(str, idx)) + ' => {')
                out += [IND * 2 + l for l in self.jump(z, inner)] + [IND + '}']
            out += [IND + '_ => m.bad_switch(),', '}']
        return self.placed_after(out, merges, nxt)

    def flat_body(self):
        order = sorted(self.num, key=lambda n: self.num[n])
        out = [f'let mut at = 0x{order[0]:06X}u32;', 'loop {', IND + 'match at {']
        for x in order:
            lines, term, _ = self.blocks[x]; t = self.succ[x]; code = list(lines)
            if term[0] == 'ret': code.append(term[1])
            elif term[0] == 'switch':
                groups = {}
                for i, z in enumerate(t): groups.setdefault(z, []).append(i)
                code.append(f'at = match {term[2]} {{')
                code += [IND + ' | '.join(map(str, i)) + f' => 0x{z:06X},' for z, i in groups.items()] + [IND + '_ => m.bad_switch(),', '};']
            elif len(t) == 1: code.append(f'at = 0x{t[0]:06X};')
            else: code.append(f'at = if {term[1][0]} {{ 0x{t[0]:06X} }} else {{ 0x{t[1]:06X} }};')
            out += [IND * 2 + f'0x{x:06X} => {{'] + [IND * 3 + l for l in code] + [IND * 2 + '}']
        return out + [IND * 2 + '_ => unreachable!(),', IND + '}', '}']

    # -------------------------------------------------------------- function
    def function(self):
        f = self.f
        self.study_ds()
        self.flat = False; self.analyse_graph(); self.open = {}; self.pending = []
        self.blocks = {s: self.block(s) for s in f.out if s in self.num}
        body = self.flat_body() if self.flat else self.node(f.entry, None)
        text = [IND + l for l in body]
        joined = '\n'.join(text); head = []
        if self.f_changes_ds:
            head.append(IND + 'let _ds = m.ds_scope();')
            if 'ds0' in joined: head.append(IND + 'let ds0 = m.ds();')
        if self.frame:
            depth, locals_ = self.frame_size()
            head += [IND + f'let frame = m.frame({depth}, {locals_});', IND + 'let fp = frame.fp;']
            if f.mem_args: head.append(IND + 'frame.arguments(&a);')
        for n, v in sorted(self.vars):
            head.append(IND + f'let mut {n} = {"false" if v in FLAGS else "W(0)"};')
        last = body[-1] if body else ''
        if not last.startswith('return'): text.append(IND + 'Regs::default()')
        else: text[-1] = IND + last[7:-1]
        self.is_async = '.await' in joined
        name = f'fn_{f.entry:06X}'
        lines = '\n'.join(head + text)
        used = lambda v, probe: v if probe in lines else '_' + v
        a, i = used('a', 'a[') if not f.mem_args else 'a', used('i', ' i.' if ' i.' in lines else '(i.')
        if '!i.' in lines or '-i.' in lines or '[i.' in lines: i = 'i'
        m = 'm' if 'm.' in lines else '_m'
        if self.is_async:
            lines = '\n'.join(IND + l for l in lines.split('\n'))
            return f'pub fn {name}({m}: &Cpu, {a}: Args, {i}: Regs) -> Later<\'_> {{\n    Box::pin(async move {{\n{lines}\n    }})\n}}\n'
        return f'pub fn {name}({m}: &Cpu, {a}: Args, {i}: Regs) -> Regs {{\n{lines}\n}}\n'


HEADER = """// Generated by tools/lift from the cartridge image; do not edit.
"""


def write(out, functions):
    """rom_XX000.rs per 0x1000 words, and lib.rs with the table"""
    files = defaultdict(list)
    for e in sorted(functions): files[e >> 12].append(e)
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob('*.rs'): old.unlink()
    for k, es in files.items():
        (out / f'rom_{k:02X}000.rs').write_text(
            HEADER + 'use care_cpu::*;\n' + ''.join(f'\n/// 0x{e:06X}\n{functions[e][0]}' for e in es), encoding='utf-8')
    t = [HEADER + """//! The cartridge's functions as Rust, one per original function, by address.
#![allow(non_snake_case, unused_variables, unused_mut, unused_assignments, unused_parens, unused_labels, unreachable_code)]
#![allow(clippy::all)]

use care_cpu::{Entry, Run};
"""]
    t += [f'#[rustfmt::skip]\nmod rom_{k:02X}000;' for k in sorted(files)]
    t.append('\n/// Sorted by address.\n#[rustfmt::skip]\npub static FUNCTIONS: &[Entry] = &[')
    for e in sorted(functions):
        t.append(f"    Entry {{ address: 0x{e:06X}, run: Run::{'Later' if functions[e][1] else 'Now'}(rom_{e >> 12:02X}000::fn_{e:06X}) }},")
    t.append('];\n')
    (out / 'lib.rs').write_text('\n'.join(t), encoding='utf-8')

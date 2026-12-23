"""C++ output for unsp_lift: expression printing, block scheduling, structuring."""
from __future__ import annotations
from collections import defaultdict
from unsp_lift import C, FLAGS, LiftError, bnot, is_bool, kids

IND = '    '


def lit(n):
    return str(n) if n < 10 else f'0x{n:X}'


def slit(n):
    return str(n - 0x10000 if n & 0x8000 else n)


class Line(str):
    """a source line; `test` marks `if (test) break;` for loop shaping"""
    test = None


class Emitter:
    def __init__(self, f):
        self.f = f; self.vars = set(); self.ntemp = 0; self.labels = set()
        self.frame = f.mem_locals or f.mem_args
        self.sets_ds = False

    # ------------------------------------------- what depends on the language
    zero = '0'
    def let(self, type_, n, text): return f'const {type_} {n} = {text};'
    def set_ds(self, text): return f'm.ds = {text};'
    def call(self, target, args, rs):
        args = ''.join(', ' + x for x in args)
        return f'm.call(0x{target:06X}{args})' if rs is None else f"m.call_with(regs({', '.join(rs)}), 0x{target:06X}{args})"
    def call_slot(self, slot, args): return f"m.call_slot({slot}{''.join(', ' + x for x in args)})"
    def ret(self, rs): return f"return regs({', '.join(rs)});" if rs else 'return {};'

    # ---------------------------------------------------------- expressions
    def var(self, name):
        if name.startswith('s') and name not in ('sp', 'sb'):
            k = int(name[1:]) if name[1:].lstrip('-').isdigit() else None
            if k is None: raise LiftError(f'undefined value {name}')
            n = f'arg{k - 3}' if k >= 3 else f'v{-k}'
        else: n = name
        self.vars.add((n, name)); return n

    def W(self, e, names):
        """string usable as a clean 0..FFFF value inside a larger expression"""
        s, prec, clean = self.p(e, names)
        if not clean: return f'Word({s})'
        return s if prec >= 9 else f'({s})'

    def any(self, e, names, prec):
        s, p, _ = self.p(e, names)
        return s if p >= prec else f'({s})'

    def top(self, e, names): return self.p(e, names)[0]

    def p(self, e, names):
        """(text, precedence, clean). names: node -> temp name"""
        if e in names: return names[e], 10, True
        k = e[0]
        if k == 'c': return lit(e[1]), 10, True
        if k == 'b': return ('true' if e[1] else 'false'), 10, True
        if k == 'fp': return (f'fp + {e[1]}' if e[1] >= 0 else f'fp - {-e[1]}'), 6, False
        if k == 'arg': return f'a[{e[1]}]', 10, True
        if k == 'in': return ('m.ds' if e[1] == 'ds' and not self.f_changes_ds else 'ds0' if e[1] == 'ds' else f'in.{e[1]}'), 10, True
        if k in ('v', 'vn'): return self.var(e[1]), 10, True
        if k == 't':
            ld = self.eff[e[2]]
            if ld[2] is not None: return f'm.far({self.top(ld[2], names)}, {self.top(ld[1], names)})', 10, True
            return f'm[{self.top(ld[1], names)}]', 10, True
        if k == 'o': raise LiftError('call result out of order')
        if k == '+':
            terms = []

            def flat(x):
                if x[0] == '+' and x not in names: flat(x[1]); flat(x[2])
                else: terms.append(x)
            flat(e); s = self.any(terms[0], names, 6)
            for t in terms[1:]:
                if t[0] == 'c' and t[1] >= 0xFF00: s += f' - {lit(0x10000 - t[1])}'
                else: s += ' + ' + self.any(t, names, 7)
            return s, 6, False
        if k == '-':
            if e[1] == C(0): return '-' + self.any(e[2], names, 9), 8, False
            return f'{self.any(e[1], names, 6)} - {self.any(e[2], names, 7)}', 6, False
        if k == '*':
            if e[2][0] == 'c': return f'{self.W(e[1], names)} * {lit(e[2][1])}u', 7, False
            return f'1u * {self.W(e[1], names)} * {self.W(e[2], names)}', 7, False
        if k in ('mulhus', 'mulhss'): return f'{k[:3]}_high_{k[4:]}({self.top(e[1], names)}, {self.top(e[2], names)})', 10, True
        if k == '~': return '~' + self.any(e[1], names, 9), 8, False
        if k == '<<': return f'{self.W(e[1], names)} << {e[2]}', 5, False
        if k == '>>': return f'{self.W(e[1], names)} >> {e[2]}', 5, True
        if k == 'asr': return f's({self.top(e[1], names)}) >> {e[2]}', 5, False
        if k in '&|^':
            ps = {'&': 3, '^': 2, '|': 1}[k]
            a, b = self.p(e[1], names), self.p(e[2], names)
            f = lambda x: x[0] if x[1] >= 8 or (x[1] == ps and k != '^') else f'({x[0]})'
            clean = (a[2] or b[2]) if k == '&' else (a[2] and b[2])
            return f'{f(a)} {k} {f(b)}', ps, clean
        if k == 'adc': return f'{self.any(e[1], names, 6)} + {self.any(e[2], names, 7)} + {self.any(e[3], names, 7)}', 6, False
        if k == 'sbc': return f'{self.any(e[1], names, 6)} - {self.any(e[2], names, 7)} - {self.any(bnot(e[3]), names, 9)}', 6, False
        if k in ('cadd', 'csub', 'sadd', 'ssub'):
            fn = {'cadd': 'carry_add', 'csub': 'carry_sub', 'sadd': 'less_add', 'ssub': 'less_sub'}[k]
            extra = '' if e[3] == ('b', k[1:] == 'sub') else ', ' + self.top(e[3], names)
            return f'{fn}({self.top(e[1], names)}, {self.top(e[2], names)}{extra})', 10, True
        if k == 'srval': raise LiftError('stores SR')
        if k == 'dsstep': return f'ds_step({self.top(e[1], names)}, {self.top(e[2], names)}, {e[3]})', 10, True
        ops = {'==': '==', '!=': '!=', 'ge': '>=', 'lt': '<', 'ule': '<=', 'ugt': '>'}
        if k in ops: return f'{self.W(e[1], names)} {ops[k]} {self.W(e[2], names)}', 4.5, True
        ops = {'slt': '<', 'sge': '>=', 'sle': '<=', 'sgt': '>'}
        if k in ops:
            q = lambda x: slit(x[1]) if x[0] == 'c' else f's({self.top(x, names)})'
            return f'{q(e[1])} {ops[k]} {q(e[2])}', 4.5, True
        if k == 'not': return '!' + self.any(e[1], names, 9), 8, True
        if k == 'and': return f'{self.any(e[1], names, 0.6)} && {self.any(e[2], names, 0.6)}', 0.6, True
        if k == 'or': return f'{self.any(e[1], names, 0.5)} || {self.any(e[2], names, 0.5)}', 0.5, True
        if k == 'bne': return f'{self.any(e[1], names, 9)} != {self.any(e[2], names, 9)}', 4.5, True
        raise LiftError(f'cannot print {k}')

    # --------------------------------------------------------------- blocks
    def block(self, s):
        """(statement lines, terminator with printed condition, uses temps)"""
        f = self.f; env, eff, term = f.out[s]; self.eff = eff
        live = f.live_out[s]; roots = f.block_roots(s, live); END = len(eff)
        # reference counts over the expression graph; position of first use
        refs = defaultdict(int); pos = {}; users = defaultdict(set)

        def visit(e, at):
            refs[e] += 1; first = e not in pos
            pos[e] = min(pos.get(e, 1 << 30), at)
            if first:
                sub = kids(e)
                if e[0] == 't':
                    ld = eff[e[2]]; sub = [ld[1]] + ([ld[2]] if ld[2] is not None else [])
                for x in sub: visit(x, at)
        for at, e in sorted(roots, key=lambda r: r[0]): visit(e, at)
        used_calls = defaultdict(set)
        for e in refs:
            if e[0] == 'o': used_calls[e[2]].add(e[3])
        barrier = [i for i, e in enumerate(eff) if e[0] in ('store', 'call', 'icall', 'irq')]
        crosses = lambda i, j: any(i < b < j for b in barrier)
        names, hoist, defined = {}, set(), set()
        # loads: inline a single use when no store or call lies between
        final = {}

        def cost(e):
            if e[0] in ('c', 'fp', 'arg', 'in', 'v', 'b', 'o'): return 0
            if e in hoist: return 0
            if e[0] == 't': return 3
            return 1 + sum(cost(x) for x in kids(e))
        # a compound value used more than once and not trivial gets a name
        order = sorted((e for e in refs if e[0] == 't'), key=lambda e: -e[2])
        for e in refs:
            if e[0] == 't' and refs[e] > 1: hoist.add(e)
        # parents, to find where an inlined load is really evaluated
        for _ in range(3):
            for e in refs:
                if e[0] not in ('c', 'fp', 'arg', 'in', 'v', 'b', 'o', 't') and refs[e] > 1 and cost(e) >= 2: hoist.add(e)
        for e in order:
            if e not in hoist and crosses(e[2], pos[e]): hoist.add(e)
        # a hoisted load is evaluated at its own place; what it contains moves there too,
        # so check again with the earlier position
        def early(e, at):
            for x in ([eff[e[2]][1]] + ([eff[e[2]][2]] if eff[e[2]][2] else [])) if e[0] == 't' else kids(e):
                if at < pos.get(x, 1 << 30): pos[x] = at
                early(x, at)
        for e in list(hoist):
            if e[0] == 't': early(e, e[2])
        for e in order:
            if e not in hoist and crosses(e[2], pos[e]): hoist.add(e)
        # an inlined load must not be evaluated before its own place either
        for e in order:
            if e not in hoist and pos[e] < e[2]: hoist.add(e)
        lines = []

        def define(e):
            """emit definitions of the named values e needs"""
            if e in defined: return
            if e in hoist and e not in defined:
                defined.add(e)
                for x in ([eff[e[2]][1]] + ([eff[e[2]][2]] if eff[e[2]][2] else [])) if e[0] == 't' else kids(e): define(x)
                self.ntemp += 1; n = f't{self.ntemp}'
                lines.append(self.let('bool' if is_bool(e) else 'Word', n, self.top(e, names))); names[e] = n
                return
            for x in ([eff[e[2]][1]] + ([eff[e[2]][2]] if eff[e[2]][2] else [])) if e[0] == 't' else kids(e): define(x)

        ds_now = f.ins[s].get('ds', ('v', 'ds')) if not self.f_sr_ds or s == f.entry else None

        def sync_ds(want):
            nonlocal ds_now
            if want == ds_now: return
            if ds_now is None and not self.f_changes_ds: return
            define(want); lines.append(self.set_ds(self.top(want, names))); ds_now = want
        for i, e in enumerate(eff):
            if e[0] == 'load':
                n = ('t', s, i)
                if n in refs and n in hoist: define(n)
            elif e[0] == 'store':
                for x in e[1:]: define(x)
                if len(e) == 4:
                    lines.append(f'm.set_far({self.top(e[3], names)}, {self.top(e[1], names)}, {self.top(e[2], names)});'); continue
                lines.append(f'm.set({self.top(e[1], names)}, {self.top(e[2], names)});')
                if e[1] == C(0x3D2F):
                    from unsp_lift import band
                    ds_now = band(e[2], C(0x3F))
            elif e[0] in ('call', 'icall'):
                sync_ds(e[4])
                for x in e[2]: define(x)
                for x in e[3].values(): define(x)
                args = [self.top(x, names) for x in e[2]]
                if e[0] == 'icall':
                    define(e[1]); text = self.call_slot(self.top(e[1], names), args)
                else:
                    rs = None
                    if e[3]:
                        order_ = ('r1', 'r2', 'r3', 'r4', 'bp'); last = max(order_.index(r) for r in e[3])
                        rs = [self.top(e[3][r], names) if r in e[3] else self.zero for r in order_[:last + 1]]
                    text = self.call(e[1], args, rs)
                u = sorted(used_calls.get(i, ()))
                if not u: lines.append(text + ';')
                else:
                    self.ntemp += 1; n = f'c{self.ntemp}'
                    if len(u) == 1: lines.append(self.let('Word', n, f'{text}.{u[0]}')); names[('o', s, i, u[0])] = n
                    else:
                        lines.append(self.let('Regs', n, text))
                        for r in u: names[('o', s, i, r)] = f'{n}.{r}'
            elif e[0] == 'irq': lines.append(f'm.interrupts(0x{e[1]:X});')
        # end of block: live variables that changed, assigned in parallel
        pend = {v: env[v] for v in sorted(live) if env.get(v, ('v', v)) != ('v', v)}
        for v in pend: define(pend[v])
        tail = None
        if term[0] == 'cond': tail = term[1]
        elif term[0] == 'switch': tail = term[2]
        rets = None
        if term[0] == 'ret':
            d = [r for r in ('r1', 'r2', 'r3', 'r4', 'bp') if r in f.demand and r not in f.keeps]
            rets = {r: env[r] for r in d}
            for r in d: define(env[r])
        def reads(e, v, seen):
            if e in names: return False
            if e == ('v', v): return True
            sub = ([eff[e[2]][1]] + ([eff[e[2]][2]] if eff[e[2]][2] else [])) if e[0] == 't' else kids(e)
            return any(reads(x, v, seen) for x in sub)
        if term[0] == 'switch':
            self.switch_at = term[3]
        if tail is not None:
            define(tail)
            # prefer the value just assigned: i = i + 1; if (i < n)
            sub = {e: v for v, e in pend.items() if e[0] not in ('c', 'fp', 'in', 'arg', 'v', 'b') and e not in names}

            def rewrite(e):
                if e in names: return e
                if e in sub: return ('vn', sub[e])
                if e[0] in ('c', 'fp', 'in', 'arg', 'v', 'vn', 'b', 'o', 't'): return e
                return (e[0],) + tuple(rewrite(x) if isinstance(x, tuple) else x for x in e[1:])
            t2 = rewrite(tail)
            loads_after = [i for i in ()]
            if any(reads(t2, v, ()) for v in pend):
                self.ntemp += 1; n = f't{self.ntemp}'
                lines.append(self.let('bool' if is_bool(tail) else 'Word', n, self.top(tail, names)))
                names[tail] = n
            else: tail = t2
        first = True
        while pend:
            ready = [v for v in pend if not any(reads(e, v, ()) for w, e in pend.items() if w != v)]
            if ready:
                for v in ready[:1]:
                    e = pend.pop(v); n = self.var(v)
                    lines.append(self.assign(n, v, e, names))
            else:
                v = next(iter(pend)); self.ntemp += 1; n = f't{self.ntemp}'
                self.var(v); lines.append(self.let('bool' if v in FLAGS else 'Word', n, self.var(v)))
                pend2 = {}
                for w, e in pend.items(): pend2[w] = self.replace(e, ('v', v), n, names) if w != v else e
                pend = pend2
        if term[0] == 'cond':
            t = (self.top(tail, names), self.top(bnot(tail), names) if tail not in names else '!' + names[tail])
            if tail == ('b', True) or tail == ('b', False): pass
            term_out = ('cond', t)
        elif term[0] == 'switch':
            term_out = ('switch', '', self.switch_base(tail, names))
        elif term[0] == 'ret':
            if not rets: term_out = ('ret', self.ret([]))
            else:
                last = max('r1 r2 r3 r4 bp'.split().index(r) for r in rets)
                term_out = ('ret', self.ret([self.top(rets[r], names) if r in rets else self.zero for r in 'r1 r2 r3 r4 bp'.split()[:last + 1]]))
        else: term_out = ('jmp',)
        scoped = self.has_const(lines)
        return lines, term_out, scoped

    def replace(self, e, old, new, names):
        if e == old:
            x = ('tmp', new); names[x] = new; return x
        if e in names: return e
        if e[0] == 't':
            # keep loads whole: name the load itself
            return e
        return (e[0],) + tuple(self.replace(x, old, new, names) if isinstance(x, tuple) else x for x in e[1:])

    def assign(self, n, v, e, names):
        if e not in names and e[0] == '+' and e[1] == ('v', v) and e[2][0] == 'c':
            k = e[2][1]
            if k == 1: return f'++{n};'
            if k == 0xFFFF: return f'--{n};'
            return f'{n} -= {lit(0x10000 - k)};' if k >= 0xFF00 else f'{n} += {lit(k)};'
        return f'{n} = {self.top(e, names)};'

    def switch_base(self, tail, names):
        from unsp_lift import add
        if tail in names: return f'Word({names[tail]} - {lit(self.f.bases[self.switch_at])})'
        return self.W(add(tail, C(-self.f.bases[self.switch_at])), names)

    # ----------------------------------------------------------- structuring
    def analyse_graph(self):
        f = self.f; succ = {}
        for s in f.out:
            t = f.blocks[s].succ; k = f.out[s][2]
            if k[0] == 'cond':
                if k[1] == ('b', True): t = [t[0]]
                elif k[1] == ('b', False): t = [t[1]]
                elif t[0] == t[1]: t = [t[0]]
            succ[s] = list(t)
        order, seen = [], set()
        stack = [(f.entry, iter(succ[f.entry]))]; seen.add(f.entry)
        while stack:
            n, it = stack[-1]
            for x in it:
                if x not in seen: seen.add(x); stack.append((x, iter(succ[x]))); break
            else: order.append(n); stack.pop()
        rpo = order[::-1]; num = {n: i for i, n in enumerate(rpo)}
        pred = defaultdict(set)
        for n in rpo:
            for x in succ[n]: pred[x].add(n)
        idom = {f.entry: f.entry}; changed = True
        while changed:
            changed = False
            for n in rpo[1:]:
                ps = [p for p in pred[n] if p in idom]; d = ps[0]
                for p in ps[1:]:
                    a, b = d, p
                    while a != b:
                        while num[a] > num[b]: a = idom[a]
                        while num[b] > num[a]: b = idom[b]
                    d = a
                if idom.get(n) != d: idom[n] = d; changed = True

        def dominates(a, b):
            while True:
                if a == b: return True
                if b == f.entry: return False
                b = idom[b]
        loops = {}
        for n in rpo:
            for x in succ[n]:
                if num[x] <= num[n]:
                    if not dominates(x, n): self.flat = True; self.succ = succ; self.num = num; return
                    body = loops.setdefault(x, {x}); work = [n]
                    while work:
                        y = work.pop()
                        if y not in body: body.add(y); work += list(pred[y])
        self.succ, self.num, self.loops, self.idom = succ, num, loops, idom
        self.follow = defaultdict(list); self.placed = set()
        for n in rpo[1:]:
            d = idom[n]
            owners = [h for h, b in loops.items() if d in b and n not in b]
            fwd = [p for p in pred[n] if num[p] < num[n]]
            if owners:
                h = min(owners, key=lambda h: num[h]); self.follow[('exit', h)].append(n); self.placed.add(n)
            elif len(fwd) >= 2: self.follow[('merge', d)].append(n); self.placed.add(n)
        for k in self.follow: self.follow[k].sort(key=lambda n: num[n])

    def label(self, n): return f'L_{n:06X}'

    def jump(self, z, ctx):
        """code for a branch to z"""
        nxt, head, brk, in_switch = ctx
        if z in self.placed or (z in self.loops and z in self.open):
            if z == nxt: return []
            if z == head: return ['continue;']
            if z == brk and not in_switch: return ['break;']
            self.labels.add(z); return [f'goto {self.label(z)};']
        return self.node(z, ctx)

    def node(self, x, ctx):
        nxt, head, brk, in_switch = ctx
        if x in self.loops and x not in self.open:
            exits = self.follow.get(('exit', x), [])
            after = exits[0] if exits else nxt
            self.open.add(x)
            body = self.seq(x, (x, x, after, False))
            self.open.discard(x)
            # a loop header reached by goto from an inner loop needs a label inside the body
            out = self.loop(body, x)
            return out + self.follows(exits, ctx)
        return self.seq(x, ctx)

    def loop(self, body, x):
        if x in self.labels and x not in self.placed:
            return ['for (;;) {', ('LABEL', x)] + [self.ind(l) for l in body] + ['}']
        ind = lambda b: [self.ind(l) for l in b]
        if body and getattr(body[0], 'test', None):
            return [f'while ({body[0].test[1]}) {{'] + ind(body[1:]) + ['}'] if len(body) > 1 else [f'while ({body[0].test[1]}) m.spin();']
        if body and getattr(body[-1], 'test', None) and not any(isinstance(l, tuple) or l.endswith('continue;') for l in body) and \
                not any(l.startswith('const ') for l in body):
            return ['do {'] + ind(body[:-1]) + [f'}} while ({body[-1].test[1]});']
        return ['for (;;) {'] + ind(body) + ['}']

    def follows(self, nodes, ctx):
        nxt, head, brk, in_switch = ctx; out = []
        for i, n in enumerate(nodes):
            c = (nodes[i + 1] if i + 1 < len(nodes) else nxt, head, brk, in_switch)
            code = self.node(n, c)
            if self.has_const(code) and i + 1 < len(nodes): code = ['{'] + [self.ind(l) for l in code] + ['}']
            out += [('LABEL', n)] + code
        return out

    def seq(self, x, ctx):
        nxt, head, brk, in_switch = ctx
        merges = self.follow.get(('merge', x), [])
        inner = (merges[0] if merges else nxt, head, brk, in_switch)
        lines, term, scoped = self.blocks[x]
        out = list(lines)
        if term[0] == 'ret': out.append(term[1])
        elif term[0] == 'jmp' or len(self.succ[x]) == 1: out += self.jump(self.succ[x][0], inner)
        elif term[0] == 'cond':
            t, e = self.jump(self.succ[x][0], inner), self.jump(self.succ[x][1], inner)
            yes, no = term[1]
            if not t: t, e, yes, no = e, t, no, yes
            ends = lambda c: bool(c) and isinstance(c[-1], str) and (c[-1].startswith(('return', 'goto', 'continue;', 'break;')))
            if e and ends(e) and not ends(t) : t, e, yes, no = e, t, no, yes
            elif e and ends(e) and ends(t) and len(e) < len(t): t, e, yes, no = e, t, no, yes
            if t:
                if len(t) == 1 and isinstance(t[0], str) and not t[0].startswith(('const ', 'if ', 'for ', 'while ')):
                    l = Line(f'if ({yes}) {t[0]}')
                    if t[0] == 'break;': l.test = (yes, no)
                    out.append(l)
                    if e and not ends(t):
                        out.append('else {'); out += [self.ind(l) for l in e] + ['}']
                    else: out += e
                else:
                    out.append(f'if ({yes}) {{'); out += [self.ind(l) for l in t]
                    if e and not ends(t): out.append('} else {'); out += [self.ind(l) for l in e] + ['}']
                    else: out += ['}'] + e
        elif term[0] == 'switch':
            targets = self.succ[x]; groups = {}
            for i, z in enumerate(targets): groups.setdefault(z, []).append(i)
            sel = term[2]
            out.append(f'switch ({sel}) {{')
            sw = (inner[0], inner[1], inner[2], True)
            items = list(groups.items())
            for z, idx in items:
                out += [' '.join(f'case {i}:' for i in idx)]
                c = self.jump(z, sw)
                out += [self.ind(l) for l in self.brace(c)]
                if not (c and isinstance(c[-1], str) and c[-1].startswith(('return', 'goto', 'continue;'))): out.append(IND + 'break;')
            out += ['default: m.bad_switch(); break;', '}']
        if merges and self.has_const(out): out = ['{'] + [self.ind(l) for l in out] + ['}']
        return out + self.follows(merges, ctx)

    @staticmethod
    def has_const(c): return any(isinstance(l, str) and l.startswith('const ') for l in c)

    def brace(self, c):
        return ['{'] + [self.ind(l) for l in c] + ['}'] if any(isinstance(l, str) and l.startswith('const ') for l in c) else c

    def ind(self, l):
        if isinstance(l, tuple): return (l[0], l[1])
        return IND + l

    def flat_body(self):
        """irreducible control flow: labelled blocks and gotos, as in the original"""
        out = []; order = sorted(self.num, key=lambda n: self.num[n])
        for i, x in enumerate(order):
            lines, term, scoped = self.blocks[x]
            nxt = order[i + 1] if i + 1 < len(order) else None

            def go(z):
                if z == nxt: return ''
                self.labels.add(z); return f'goto {self.label(z)};'
            code = list(lines); t = self.succ[x]
            if term[0] == 'ret': code.append(term[1])
            elif term[0] == 'switch': raise LiftError('irreducible control flow with a jump table')
            elif len(t) == 1: code += [go(t[0])] if go(t[0]) else []
            else:
                a, b = go(t[0]), go(t[1])
                if a: code.append(f'if ({term[1][0]}) {a}')
                if b: code.append(b if a else f'if ({term[1][1]}) {b}')
            out += [('LABEL', x)] + (['{'] + [self.ind(l) for l in code] + ['}'] if scoped else code)
        return out

    # -------------------------------------------------------------- function
    def study_ds(self):
        """how the function uses the data segment"""
        f = self.f
        self.f_reg_ds = any(e[0] == 'store' and e[1] == C(0x3D2F) for o in f.out.values() for e in o[1])
        ds_vals = {o[0]['ds'] for o in f.out.values()} | {e[4] for o in f.out.values() for e in o[1] if e[0] in ('call', 'icall')}
        from unsp_lift import band
        via_reg = {band(e[2], C(0x3F)) for o in f.out.values() for e in o[1] if e[0] == 'store' and e[1] == C(0x3D2F)}
        self.f_sr_ds = bool(ds_vals - via_reg - {('in', 'ds'), ('v', 'ds')})
        calls = any(e[0] in ('call', 'icall') for o in f.out.values() for e in o[1])
        self.f_changes_ds = self.f_reg_ds or (self.f_sr_ds and calls)
        if not calls and not self.f_reg_ds: self.f_changes_ds = False

    def frame_size(self):
        """words the frame reserves, and words of locals in it"""
        f = self.f
        low = min([0] + [e[5] for o in f.out.values() for e in o[1] if e[0] in ('call', 'icall')] + [(f.local_low or 0) - 1])
        return -low + 2, -(f.local_low or 0) if f.mem_locals else 0

    def function(self):
        f = self.f
        self.study_ds()
        self.flat = False; self.analyse_graph(); self.open = set(); self.pending = []
        self.blocks = {s: self.block(s) for s in f.out if s in self.num}
        body = self.flat_body() if self.flat else self.node(f.entry, (None, None, None, False))
        text = []
        for l in body:
            if isinstance(l, tuple):
                if l[1] in self.labels: text.append(f'{self.label(l[1])}:;')
            else: text.append(IND + str(l))
        head = []
        if self.f_changes_ds: head.append(IND + 'const DsScope ds_scope(m); const Word ds0 = m.ds;'.replace(' const Word ds0 = m.ds;', '') if not any('ds0' in str(l) for l in text) else IND + 'const DsScope ds_scope(m); const Word ds0 = m.ds;')
        if self.frame:
            depth, locals_ = self.frame_size()
            head.append(IND + f'const Frame frame(m, {depth}, {locals_}); const Word fp = frame.fp;')
            if f.mem_args: head.append(IND + 'frame.arguments(a);')
        decl = {}
        for n, v in sorted(self.vars):
            decl.setdefault('bool' if v in FLAGS else 'Word', []).append(n)
        for t, ns in sorted(decl.items()):
            z = 'false' if t == 'bool' else '0'
            head.append(IND + f'{t} ' + ', '.join(f'{n} = {z}' for n in ns) + ';')
        joined = '\n'.join(text)
        a = 'a' if 'a[' in joined or f.mem_args else ''
        i = 'in' if 'in.' in joined else ''
        c = 'm' if 'm.' in joined or 'm[' in joined or head and any('(m' in h for h in head) else ''
        return f'Regs fn_{f.entry:06X}(Cpu&{" " + c if c else ""}, Args{" " + a if a else ""}, Regs{" " + i if i else ""}) {{\n' + '\n'.join(head + text) + '\n}\n'

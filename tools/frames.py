#!/usr/bin/env python3
"""Stack frame analysis: parameter layout of every function.

The original was compiled by Lattice C 5 with 16-bit ints (-w): arguments
are pushed right to left, words as 2 bytes, longs/pointers as 4 bytes,
and the caller pops them.  We walk each function's control-flow graph
tracking the stack pointer offset relative to the entry (0 = return
address) and the frame pointer after LINK A5; every access to a
positive offset >= 4 is a parameter access.

Output: frames.json  { "0x10018": {"params": [[0, 4], [4, 2]], "link": -4,
                                    "saved": "d2-d7/a2-a3", "ok": true}, ... }
offsets are relative to the first parameter.
usage: frames.py EXE OUT.json
"""
import sys, os, json, collections
from capstone import m68k as M
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
from disasm import s16, ea_layout

SZ = {'b': 1, 'w': 2, 'l': 4}


def opsize(ins):
    mn = ins.mnemonic
    if '.' in mn:
        return SZ.get(mn.split('.')[-1], 4)
    base = mn
    if base in ('lea', 'pea', 'jsr', 'jmp'):
        return 0
    return 4


class Frame:
    def __init__(self, p, f):
        self.p, self.f = p, f
        self.params = collections.defaultdict(set)   # offset -> sizes
        self.addr_taken = set()
        self.fpr = M.M68K_REG_A5
        self.ptrs = set()
        self.ok = True
        self.why = ''
        self.link = None
        self.calls = []                               # (site, callee, sp_depth)

    def fail(self, why):
        self.ok = False
        if not self.why:
            self.why = why

    def access(self, off, size, ins):
        if off >= 4:
            if size == 4 and ins.mnemonic.startswith('movea'):
                self.ptrs.add(off - 4)
            if size:
                self.params[off - 4].add(size)
            else:
                self.addr_taken.add(off - 4)

    def run(self):
        p = self.p
        seen = {}
        todo = [(self.f, 0, None)]     # addr, sp (relative to entry), a5 (rel)
        while todo:
            a, sp, a5 = todo.pop()
            while True:
                if a in seen:
                    if seen[a][0] != sp:
                        self.fail('sp mismatch at %x' % a)
                    break
                ins = p.insn.get(a)
                if ins is None:
                    self.fail('no insn %x' % a)
                    break
                seen[a] = (sp, a5)
                mn = ins.mnemonic
                base = mn.split('.')[0]
                sz = opsize(ins)
                ops = list(ins.operands)
                lay = ea_layout(ins)
                # memory operands relative to sp / a5
                for i, op in enumerate(ops):
                    if op.type != M.M68K_OP_MEM:
                        continue
                    m = op.address_mode
                    r = op.mem.base_reg or op.reg
                    if base == 'movem':
                        r = M.M68K_REG_A0 + (p.w(a) & 7)
                    if m in (3, 6):
                        d = s16(p.w(lay[i][0])) if m == 6 else 0
                        if base == 'lea' and ops[-1].type == M.M68K_OP_REG and ops[-1].reg == M.M68K_REG_A7:
                            continue        # lea d(sp),sp: stack adjustment, not an access
                        s = 0 if base in ('lea', 'pea') else (sz if base != 'movem' else 0)
                        offs = [d]
                        if base == 'movem' and i == 0:
                            # movem.x d(sp),regs: reads one parameter per register
                            rb = ops[1].register_bits
                            offs = [d + k * sz for k in range(bin(rb).count('1'))]
                            s = sz
                        for d in offs:
                            if r == M.M68K_REG_A7:
                                self.access(sp + d, s, ins)
                            elif r == self.fpr and a5 is not None:
                                self.access(a5 + d, s, ins)
                # stack pointer effects
                nsp = sp
                for op in ops:
                    if op.type == M.M68K_OP_MEM and (op.mem.base_reg or op.reg) == M.M68K_REG_A7 \
                            and base != 'movem':
                        if op.address_mode == 5:
                            nsp -= max(sz, 2)
                        elif op.address_mode == 4:
                            nsp += max(sz, 2)
                if base == 'movem':
                    nreg = bin(ops[0].register_bits if ops[0].type == M.M68K_OP_REG_BITS
                               else ops[1].register_bits).count('1')
                    ea = p.w(a) & 0x3f
                    if ea == 0x27:
                        nsp -= nreg * sz
                    elif ea == 0x1f:
                        nsp += nreg * sz
                elif base == 'pea':
                    nsp -= 4
                elif base == 'link':
                    self.fpr = ops[0].reg       # A5 for Lattice, A6 in hand-written code
                    nsp -= 4
                    a5 = nsp
                    nsp += s16(ops[1].imm)
                    self.link = s16(ops[1].imm)
                elif base == 'unlk':
                    if a5 is None:
                        self.fail('unlk without link')
                    else:
                        nsp = a5 + 4
                    a5 = None
                elif ops and ops[-1].type == M.M68K_OP_REG and ops[-1].reg == M.M68K_REG_A7:
                    if base in ('addq', 'subq', 'adda', 'suba') and ops[0].type == M.M68K_OP_IMM:
                        v = ops[0].imm if base in ('addq', 'subq') else (
                            s16(ops[0].imm) if mn.endswith('.w') else ops[0].imm)
                        if v >= 0x80000000:
                            v -= 0x100000000
                        nsp += v if base.startswith('add') else -v
                    elif base == 'lea' and ops[0].address_mode == 6 and \
                            (ops[0].mem.base_reg or ops[0].reg) == M.M68K_REG_A7:
                        nsp += s16(p.w(lay[0][0]))
                    else:
                        self.fail('sp modified by %s %s at %x' % (mn, ins.op_str, a))
                        return
                if ops and ops[-1].type == M.M68K_OP_REG and ops[-1].reg == self.fpr \
                        and base not in ('link', 'unlk', 'cmpa', 'tst'):
                    a5 = None          # a5 reused as a general register
                # control flow
                tg = [t for i, k, t in p.op_refs(ins) if k == 'br']
                if base in ('bsr', 'jsr'):
                    callee = None
                    for i, k, t in p.op_refs(ins):
                        if k in ('br', 'pc'):
                            callee = t
                        elif k == 'a4' and t in p.alv:
                            callee = p.alv[t]
                    self.calls.append((a, callee, nsp))
                    sp = nsp
                    a += ins.size
                    continue
                if base in ('rts', 'rte', 'rtr'):
                    if nsp != 0 and base == 'rts':
                        self.fail('rts with sp %d at %x' % (nsp, a))
                    break
                if base == 'jmp':
                    if ops[0].address_mode in (12, 13) and (a + 2) in [x[0] + 0 for x in []]:
                        pass
                    # switch tables
                    for tab, (b, n, tgs) in p.jtabs.items():
                        if b in [t for i, k, t in p.op_refs(ins) if k == 'pc']:
                            for t in tgs:
                                todo.append((t, nsp, a5))
                    break
                if base == 'bra':
                    todo.append((tg[0], nsp, a5))
                    break
                if base.startswith('b') and tg and base not in ('btst', 'bset', 'bclr', 'bchg'):
                    todo.append((tg[0], nsp, a5))
                elif base.startswith('db') and tg:
                    todo.append((tg[0], nsp, a5))
                sp = nsp
                a += ins.size
        self.depths = seen

    def layout(self):
        """parameter list [(offset, size, kind)] in push order.
        A char argument is pushed as a word; the callee reads its low byte
        (odd offset).  Gaps (unused parameters) are filled with words."""
        acc = {}
        for o, sizes in self.params.items():
            for sz in sizes:
                if sz == 1:
                    o2, k = (o - 1, 'byte') if o & 1 else (o, 'byte')
                    acc.setdefault(o2, set()).add((2, k))
                elif sz == 2 and o & 2 and (o - 2) in self.params and 4 in self.params[o - 2]:
                    # low word of a long parameter
                    acc.setdefault(o - 2, set()).add((4, 'long'))
                else:
                    acc.setdefault(o, set()).add((sz, 'word' if sz == 2 else 'long'))
        for o in self.addr_taken:
            acc.setdefault(o - (o & 1), set()).add((2, 'addr'))
        out = []
        pos = 0
        for o in sorted(acc):
            if o < pos:
                continue
            while pos < o:
                out.append([pos, 2, 'gap'])
                pos += 2
            sz, k = max(acc[o])
            if sz == 4 and o in self.ptrs:
                k = 'ptr'
            out.append([o, sz, k])
            pos = o + sz
        return out


def main():
    p = disasm.analyse(sys.argv[1])
    out = {}
    bad = 0
    for f in sorted(p.funcs):
        if f not in p.insn:
            continue
        fr = Frame(p, f)
        try:
            fr.run()
        except Exception as e:
            fr.fail('exception %s' % e)
        if not fr.ok:
            bad += 1
        out[hex(f)] = {'params': fr.layout(), 'link': fr.link, 'ok': fr.ok, 'why': fr.why,
                       'calls': [[hex(s), hex(c) if c else None, d] for s, c, d in fr.calls]}
    json.dump(out, open(sys.argv[2], 'w'), indent=0)
    print('functions', len(out), 'not analysable', bad)


if __name__ == '__main__':
    main()

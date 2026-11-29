#!/usr/bin/env python3
"""Find call sites where the caller reads D1/A0/A1 after the call before
writing them, i.e. it relies on the callee preserving a scratch register
(possible with the Lattice optimizer).  Such callees must keep the
register when they are rewritten in C.  Output: build/scratchuse.json"""
import sys, os, json, collections
from capstone import m68k as M
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
p = disasm.analyse(sys.argv[1] if len(sys.argv) > 1 else 'orig/pod.exe')
R = {M.M68K_REG_D1: 'd1', M.M68K_REG_A0: 'a0', M.M68K_REG_A1: 'a1'}


def regs_of(ins, op):
    out = set()
    if op.type == M.M68K_OP_REG:
        out.add(op.reg)
    elif op.type == M.M68K_OP_MEM:
        for r in (op.mem.base_reg, op.mem.index_reg, op.reg):
            if r:
                out.add(r)
    elif op.type == M.M68K_OP_REG_BITS:
        b = op.register_bits
        for i in range(8):
            if b & (1 << i): out.add(M.M68K_REG_D0 + i)
            if b & (1 << (i + 8)): out.add(M.M68K_REG_A0 + i)
    return out


res = collections.defaultdict(set)
for a, ins in p.insn.items():
    base = ins.mnemonic.split('.')[0]
    if base not in ('jsr', 'bsr'):
        continue
    callee = None
    for i, k, t in p.op_refs(ins):
        if k in ('br', 'pc'):
            callee = t
        elif k == 'a4' and t in p.alv:
            callee = p.alv[t]
    if callee is None:
        continue
    live = set(R)
    x = a + ins.size
    for _ in range(12):
        i2 = p.insn.get(x)
        if i2 is None or not live:
            break
        b2 = i2.mnemonic.split('.')[0]
        ops = list(i2.operands)
        reads, writes = set(), set()
        for k, op in enumerate(ops):
            rs = regs_of(i2, op)
            last = k == len(ops) - 1 and len(ops) > 1
            if last and op.type == M.M68K_OP_REG and b2 in ('move', 'movea', 'moveq', 'lea', 'clr'):
                writes |= rs
            elif last and op.type == M.M68K_OP_REG_BITS and b2 == 'movem' and ops[0].type == M.M68K_OP_MEM:
                writes |= rs
            else:
                reads |= rs
        if b2 == 'clr' and ops[0].type == M.M68K_OP_REG:
            writes |= regs_of(i2, ops[0]); reads -= regs_of(i2, ops[0])
        for r in list(live):
            if r in reads:
                res[callee].add(R[r]); live.discard(r)
            elif r in writes:
                live.discard(r)
        if b2 in ('jsr', 'bsr', 'rts', 'bra', 'jmp') or (b2.startswith('b') and b2 not in ('btst', 'bset', 'bclr', 'bchg')):
            break
        x += i2.size
out = {hex(k): sorted(v) for k, v in sorted(res.items())}
json.dump(out, open('build/scratchuse.json', 'w'), indent=0)
print('callees whose scratch registers are relied upon:', len(out))
cf = {int(l.split()[0], 16) for l in open('c_funcs.txt') if l.strip() and not l.startswith('#')}
hit = [k for k in out if int(k, 16) in cf]
print('of which now in C:', len(hit), hit[:30])

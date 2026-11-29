#!/usr/bin/env python3
"""Recursive-descent 68000 disassembler for the Pools of Darkness executable.

Capstone decodes the instructions; this tool does the program analysis
(code/data separation, functions, jump tables, ALV thunks, A4 small-data
references).  tools/emit.py formats the result as reassemblable source.

Address model (same as tools/hunkfile.py and the Ghidra import):
    CODE  hunk 0 at $010000
    DATA  hunk 1 at $070000   (A4 = $077FFE, Lattice small-data base)
    BSS   hunk 2 at $080000

usage: disasm.py EXE DB.json
"""
import sys, os, json, struct, collections
import capstone
from capstone import m68k as M

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hunkfile

A4BASE = 0x77FFE
CS = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_BIG_ENDIAN | capstone.CS_MODE_M68K_000)
CS.detail = True

BAD_AM = {9, 10, 14, 15}          # memory-indirect (68020+)
INDEXED = {7, 8, 12, 13}          # d8(An,Xi) / d8(PC,Xi)  (8/13: Capstone's disp==0 form)
PCMODES = {11, 12, 13}
REJECT = ('bf', 'cas', 'chk2', 'cmp2', 'pack', 'unpk', 'rtd', 'callm', 'rtm', 'extb',
          'link.l', 'f', 'move16', 'cinv', 'cpush', 'pflush', 'ptest', 'pmove', 'bkpt',
          'movec', 'moves', 'tbl', 'lpstop', 'divsl', 'divul', 'muls.l', 'mulu.l',
          'divs.l', 'divu.l', 'chk.l', 'trapcc', 'trapt', 'trapf', 'traphi', 'trapls',
          'trapcs', 'trapne', 'trapeq', 'trapvc', 'trapvs', 'trappl', 'trapmi', 'trapge',
          'traplt', 'trapgt', 'traple', 'tst.b a')
ENDS = ('rts', 'rte', 'rtr', 'jmp', 'bra', 'illegal')
BITOPS = ('btst', 'bset', 'bclr', 'bchg')
QUICK = ('moveq', 'addq', 'subq', 'trap')
SHIFTS = ('lsl', 'lsr', 'asl', 'asr', 'rol', 'ror', 'roxl', 'roxr')


def s8(v):
    v &= 0xFF
    return v - 0x100 if v & 0x80 else v


def s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def ea_layout(ins):
    """For every operand return (ext_addr, ext_len): where its extension
    words live inside the instruction.  68000 order: opword, [movem mask],
    source extension, destination extension."""
    a = ins.address + 2
    mn = ins.mnemonic
    base = mn.split('.')[0]
    if base == 'movem':
        a += 2
    out = []
    for op in ins.operands:
        n = 0
        if op.type == M.M68K_OP_IMM:
            if base in QUICK or base in SHIFTS:
                n = 0
            elif base in BITOPS:
                n = 2
            elif base in ('stop', 'link'):
                n = 2
            else:
                n = 4 if mn.endswith('.l') else 2
        elif op.type == M.M68K_OP_MEM:
            m = op.address_mode
            if m in (6, 7, 8, 11, 12, 13, 16):
                n = 2
            elif m == 17:
                n = 4
        elif op.type == M.M68K_OP_BR_DISP:
            n = 2 if base.startswith('db') else {1: 0, 2: 2, 4: 4}[op.br_disp.disp_size]
        out.append((a, n))
        a += n
    return out


class Prog:
    def __init__(self, exe):
        self.hunks = hunkfile.load(exe)
        self.img, self.reloc = hunkfile.image(self.hunks)
        self.code, self.data = self.hunks[0], self.hunks[1]
        self.cend = self.code.base + len(self.code.data)
        self.insn = {}
        self.owner = {}
        self.funcs = set()
        self.labels = {}
        self.xrefs = collections.defaultdict(set)
        self.jtabs = {}
        self.bad = set(); self.overlap = set(); self.unresolved = set()
        self.pcrefs = set(); self.heur = set(); self.fn_of = {}
        # ALV thunks in the data hunk: 4EF9 <abs32 reloc to code>
        self.alv = {}
        for r, t in self.reloc.items():
            if t == 0 and self.in_data(r) and self.b(r - 2, 2) == b'\x4e\xf9':
                self.alv[r - 2] = self.l(r)

    # -- memory --------------------------------------------------------
    def in_code(self, a): return self.code.base <= a < self.cend
    def in_data(self, a): return self.data.base <= a < self.data.end
    def b(self, a, n):
        o = a - hunkfile.BASES[0]
        return bytes(self.img[o:o + n])
    def w(self, a): return struct.unpack('>H', self.b(a, 2))[0]
    def l(self, a): return struct.unpack('>I', self.b(a, 4))[0]

    # -- decoding ------------------------------------------------------
    def decode(self, a):
        if a in self.insn:
            return self.insn[a]
        if not self.in_code(a) or a & 1:
            return None
        ins = next(CS.disasm(self.b(a, 10), a), None)
        if ins is None or ins.id == 0 or ins.mnemonic == 'dc.w':
            return None
        if a + ins.size > self.cend or '[' in ins.op_str or '*' in ins.op_str:
            return None
        if (ins.mnemonic + ' ' + ins.op_str).startswith(REJECT):
            return None
        lay = ea_layout(ins)
        # byte immediates: the high byte of the extension word must be zero
        if ins.mnemonic.endswith('.b') and ins.operands and ins.operands[0].type == M.M68K_OP_IMM:
            ea, n = lay[0]
            if n == 2 and self.b(ea, 1) != b'\0':
                return None
        for (ea, n), op in zip(lay, ins.operands):
            if op.type == M.M68K_OP_MEM and op.address_mode in BAD_AM:
                return None
            if op.type == M.M68K_OP_REG_PAIR:
                return None
            if op.type == M.M68K_OP_MEM and op.address_mode in INDEXED:
                if self.w(ea) & 0x0700:          # brief format only on 68000
                    return None
        if sum(n for ea, n in lay) + 2 + (2 if ins.mnemonic.startswith('movem') else 0) != ins.size:
            self.layout_mismatch.add(a)
        return ins

    def op_refs(self, ins):
        """yield (operand index, kind, target): br / pc / a4 references"""
        lay = ea_layout(ins)
        for i, op in enumerate(ins.operands):
            if op.type == M.M68K_OP_BR_DISP:
                yield i, 'br', ins.address + 2 + op.br_disp.disp
            elif op.type == M.M68K_OP_MEM and op.address_mode in PCMODES:
                ea = lay[i][0]
                d = s16(op.mem.disp) if op.address_mode == 11 else s8(self.w(ea))
                yield i, 'pc', ea + d
            elif op.type == M.M68K_OP_MEM and op.address_mode == 6 and op.mem.base_reg == M.M68K_REG_A4:
                yield i, 'a4', A4BASE + s16(op.mem.disp)

    # -- tracing -------------------------------------------------------
    def jumptable(self, a, ins):
        """Lattice switch:  cmpi.w #n,d0 / bcc dflt / add.w d0,d0 /
        move.w T(pc,d0.w),d0 / jmp B(pc,d0.w)   (T: n words, B-relative)"""
        mv = self.insn.get(a - 4)
        if mv is None or not mv.mnemonic.startswith('move.w'):
            return None
        refs = [t for i, k, t in self.op_refs(mv) if k == 'pc']
        if not refs:
            le = self.insn.get(a - 8)
            if le is not None and le.mnemonic.startswith('lea') and mv.operands[0].address_mode in (7, 8):
                refs = [t for i, k, t in self.op_refs(le) if k == 'pc']
                a = a - 4
            if not refs:
                return None
        tab = refs[0]
        base = [t for i, k, t in self.op_refs(ins) if k == 'pc'][0]
        n = None
        for back in range(2, 14, 2):
            q = self.insn.get(a - 4 - back)
            if q and q.mnemonic.startswith('cmpi') and q.operands[0].type == M.M68K_OP_IMM:
                n = q.operands[0].imm
                break
        if n is None:
            return None
        tg = [base + s16(self.w(tab + 2 * i)) for i in range(n)]
        self.jtabs[tab] = (base, n, tg)
        self.labels[tab] = 'jtab'
        for k in range(2 * n):              # table bytes are data, never code
            self.owner.setdefault(tab + k, tab)
        return tg

    def addfunc(self, t):
        if self.in_code(t):
            self.funcs.add(t); self.labels[t] = 'func'; self.ftodo.append(t)

    def trace(self, start, func):
        todo = [start]
        while todo:
            a = todo.pop()
            while True:
                if a in self.insn:
                    break
                ins = self.decode(a)
                if ins is None:
                    self.bad.add((a, func))
                    break
                if any(a + k in self.owner for k in range(ins.size)):
                    self.overlap.add(a)
                    break
                self.insn[a] = ins
                for k in range(ins.size):
                    self.owner.setdefault(a + k, a)
                self.fn_of[a] = func
                mn = ins.mnemonic
                m = mn.split('.')[0]
                isjt = m == 'jmp' and ins.operands[0].type == M.M68K_OP_MEM and \
                    ins.operands[0].address_mode in (12, 13)
                for i, kind, t in self.op_refs(ins):
                    self.xrefs[t].add(a)
                    if kind == 'a4':
                        if t in self.alv:
                            tgt = self.alv[t]
                            self.xrefs[tgt].add(a)
                            self.addfunc(tgt)
                        continue
                    if not self.in_code(t):
                        continue
                    if m in ('bsr', 'jsr'):
                        self.addfunc(t)
                    elif isjt:
                        self.labels.setdefault(t, 'code')
                    elif kind == 'pc' and m in ('lea', 'pea'):
                        self.labels.setdefault(t, 'data'); self.pcrefs.add(t); self.cand.add(t)
                    elif kind == 'pc' and m != 'jmp':
                        self.labels.setdefault(t, 'data'); self.pcrefs.add(t)
                    else:
                        self.labels.setdefault(t, 'code'); todo.append(t)
                for r in range(a + 2, a + ins.size):
                    if r in self.reloc:
                        v = self.l(r)
                        self.xrefs[v].add(a)
                        if self.in_code(v):
                            if m in ('jsr', 'jmp') or (m in ('pea', 'lea', 'move') and self.probe(v)):
                                self.addfunc(v)
                            else:
                                self.labels.setdefault(v, 'code')
                        else:
                            self.labels.setdefault(v, 'data')
                if isjt:
                    tg = self.jumptable(a, ins)
                    if tg:
                        for t in tg:
                            self.labels.setdefault(t, 'code'); self.xrefs[t].add(a); todo.append(t)
                    else:
                        self.unresolved.add(a)
                if m in ENDS:
                    break
                a += ins.size

    def probe(self, start, limit=4000):
        """Decode-only flow walk from a candidate entry point (no state is
        changed).  True when every reachable instruction decodes, all
        branch targets are even and inside the code hunk, and nothing
        overlaps already-known instructions at a different boundary."""
        if start & 1 or not self.in_code(start):
            return False
        if self.is_string(start):
            return False
        seen = set(); todo = [start]; n = 0
        while todo:
            a = todo.pop()
            while a not in seen:
                if a in self.insn:
                    break
                if a in self.owner:
                    return False
                ins = self.decode(a)
                if ins is None or any(a + k in self.owner for k in range(ins.size)):
                    return False
                seen.add(a); n += 1
                if n > limit:
                    return False
                m = ins.mnemonic.split('.')[0]
                for i, kind, t in self.op_refs(ins):
                    if kind in ('br',) or (kind == 'pc' and m == 'jmp' and ins.operands[0].address_mode == 11):
                        if t & 1 or not self.in_code(t):
                            return False
                        if m not in ('bsr', 'jsr'):
                            todo.append(t)
                    elif kind == 'pc' and m in ('jsr',):
                        if t & 1:
                            return False
                if m in ENDS:
                    break
                a += ins.size
        return True

    def probe_strict(self, start):
        """probe() plus: no 0000 opwords (zero data), reaches rts"""
        if not self.probe(start):
            return False
        a = start; seen = 0
        while True:
            ins = self.decode(a)
            if ins is None or ins.bytes[:2] == b'\0\0':
                return False
            m = ins.mnemonic.split('.')[0]
            if m in ('rts', 'jmp', 'bra'):
                return True
            a += ins.size; seen += 1
            if seen > 3000 or a in self.insn:
                return seen > 0

    def dead_code(self):
        """Unreferenced code (whole Lattice object modules are linked, so
        unused functions stay in the binary).  Candidates: the start of a
        gap, or the first even address after a NUL-terminated string."""
        while True:
            new = False
            for s, e in self.gaps():
                cands = [s + (s & 1)]
                a = s
                while a < e:
                    if self.b(a, 1) == b'\0' and a + 1 < e:
                        n = a + 1
                        while n < e and self.b(n, 1) == b'\0':
                            n += 1
                        n += n & 1
                        if n < e:
                            cands.append(n)
                        a = n
                    else:
                        a += 1
                for c in cands:
                    if c in self.insn or c in self.jtabs or c in self.tried_dead:
                        continue
                    self.tried_dead.add(c)
                    if self.is_string(c) or self.short_string(c):
                        continue
                    if self.probe_strict(c):
                        self.dead.add(c); self.addfunc(c); self.drain(); new = True
                        break
            if not new:
                break

    def short_string(self, a):
        """a run of short C strings (e.g. "%s", "'s", " ") followed, at
        the next even address, by a function prologue: string constants
        that a lea/pea points to, not code"""
        n = a
        nstr = 0
        while n < a + 64:
            k = 0
            while self.in_code(n + k) and 32 <= self.b(n + k, 1)[0] < 127:
                k += 1
            if k == 0 or k > 40 or self.b(n + k, 1) != b'\0':
                break
            nstr += 1
            n += k + 1
            while self.b(n, 1) == b'\0' and not (n & 1 == 0 and self.b(n, 2) in (b'\x4e\x55', b'\x48\xe7')):
                n += 1
            if n & 1 == 0 and self.b(n, 2) in (b'\x4e\x55', b'\x48\xe7'):
                return True
            n += n & 1 if self.b(n, 1) == b'\0' else 0
        return False

    def is_string(self, a):
        """at least 4 printable characters followed by NUL"""
        k = 0
        while self.in_code(a + k) and 32 <= self.b(a + k, 1)[0] < 127:
            k += 1
        return k >= 4 and self.b(a + k, 1) == b'\0'

    def drain(self):
        while self.ftodo:
            f = self.ftodo.pop()
            if f not in self.insn:
                self.trace(f, f)

    def run(self):
        self.layout_mismatch = set()
        self.ftodo = []
        self.cand = set(); self.cfuncs = set()
        self.addfunc(self.code.base)
        for r, tgt in self.reloc.items():
            v = self.l(r)
            self.xrefs[v].add(r)
            if tgt == 0 and self.in_data(r) and r - 2 not in self.alv:
                self.cand.add(v)
        for v in self.alv.values():
            self.addfunc(v)
        self.drain()
        # data->code pointers: function tables or pointers to constants
        done = set()
        while self.cand - done:
            for v in sorted(self.cand - done):
                done.add(v)
                if v not in self.insn and not self.short_string(v) and self.probe(v):
                    self.addfunc(v); self.drain()
                    self.cfuncs.add(v)
                elif v not in self.insn:
                    self.labels.setdefault(v, 'data')
        self.scan_gaps()
        self.dead = set(); self.tried_dead = set()
        self.dead_code()

    def gaps(self):
        out = []
        a = self.code.base
        while a < self.cend:
            if a in self.owner:
                a += 1; continue
            s = a
            while a < self.cend and a not in self.owner:
                a += 1
            out.append((s, a))
        return out

    def scan_gaps(self):
        """Unreferenced functions (reached only through computed pointers):
        a gap that starts, after zero padding, with a Lattice prologue."""
        tried = set()
        while True:
            new = False
            for s, e in self.gaps():
                a = s
                while a < e and self.b(a, 2) == b'\0\0':
                    a += 2
                if a >= e or a & 1 or a in tried:
                    continue
                tried.add(a)
                bb = self.b(a, 2)
                if bb in (b'\x4e\x55', b'\x48\xe7') and self.probe(a):
                    self.heur.add(a)
                    self.addfunc(a)
                    self.drain()
                    new = True
            if not new:
                break

    def save(self, out):
        a4refs = collections.defaultdict(set)
        for a, ins in self.insn.items():
            for i, k, t in self.op_refs(ins):
                if k == 'a4':
                    a4refs[t].add(a)
        fl = sorted(self.funcs & set(self.insn))
        db = {
            'functions': [hex(f) for f in fl],
            'heuristic': [hex(f) for f in sorted(self.heur)],
            'dead': [hex(f) for f in sorted(self.dead)],
            'labels': {hex(k): v for k, v in sorted(self.labels.items())},
            'jtabs': {hex(k): [hex(v[0]), v[1], [hex(x) for x in v[2]]] for k, v in self.jtabs.items()},
            'alv': {hex(k): hex(v) for k, v in sorted(self.alv.items())},
            'bad': sorted(hex(a) for a, f in self.bad),
            'unresolved': sorted(hex(a) for a in self.unresolved),
            'overlap': sorted(hex(a) for a in self.overlap),
            'layout_mismatch': sorted(hex(a) for a in self.layout_mismatch),
            'gaps': [[hex(s), hex(e)] for s, e in self.gaps()],
            'a4refs': {hex(k): sorted(hex(x) for x in v) for k, v in sorted(a4refs.items())},
            'pcrefs': sorted(hex(a) for a in self.pcrefs),
        }
        json.dump(db, open(out, 'w'), indent=0)
        print('functions', len(fl), 'heuristic', len(self.heur), 'dead', len(self.dead), 'insns', len(self.insn),
              'bad', len(self.bad), 'unresolved', len(self.unresolved), 'overlap', len(self.overlap),
              'layout', len(self.layout_mismatch),
              'gaps', len(db['gaps']), 'gap bytes', sum(e - s for s, e in self.gaps()),
              'alv', len(self.alv))


def analyse(exe):
    p = Prog(exe)
    p.run()
    return p


if __name__ == '__main__':
    analyse(sys.argv[1]).save(sys.argv[2])

#!/usr/bin/env python3
"""Emit reassemblable 68000 source from the disassembler analysis.

Every address that the program refers to becomes a symbol, so the code
can be moved, split into modules and replaced by C piece by piece.

Symbol naming (overridable by names.json: {"0x1a2b4": "my_name"}):
    FUN_xxxxx   function            LAB_xxxxx  code label
    DAT_xxxxx   data object         JTAB_xxxxx switch table (code hunk)
    ALV_xxxxx   ALV thunk in DATA (jmp to a far function)

usage: emit.py EXE OUT.asm [--names names.json] [--verify-mode]

--verify-mode   one file, A4 references written as (sym-LINKERDB)(a4) and
                BSS as zero bytes, so vasm -Fhunkexe can rebuild the exact
                executable without a linker (used by tools/roundtrip.py).
"""
import sys, os, json, struct, argparse
from capstone import m68k as M

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
from disasm import s8, s16, ea_layout, A4BASE


class Emitter:
    def __init__(self, p, names=None, verify=False):
        self.p = p
        self.verify = verify
        self.names = {int(k, 16): v for k, v in (names or {}).items()}
        self.refd = set()           # every address used as a symbol
        self.need_label = set()

    # -- naming ---------------------------------------------------------
    def sym(self, a):
        p = self.p
        self.need_label.add(a)
        if a in self.names:
            return self.names[a]
        if a == A4BASE:
            return '_LinkerDB'
        if p.in_code(a):
            if a in p.funcs and a in p.insn:
                return 'FUN_%05x' % a
            if a in p.jtabs:
                return 'JTAB_%05x' % a
            return 'LAB_%05x' % a
        if a in p.alv:
            return 'ALV_%05x' % a
        return 'DAT_%05x' % a

    def symoff(self, a):
        """symbol for address a; if a is inside an object without its own
        label (e.g. end of BSS, past-the-end pointers) use base+off"""
        return self.sym(a)

    # -- operands -------------------------------------------------------
    def reg(self, ins, r):
        n = ins.reg_name(r)
        return {'a7': 'sp'}.get(n, n)

    def imm_str(self, ins, op, val):
        sz = ins.mnemonic.split('.')[-1] if '.' in ins.mnemonic else 'l'
        if ins.mnemonic.startswith('moveq'):
            v = s8(val)
            return '#%d' % v if -10 < v < 10 else ('#-$%x' % -v if v < 0 else '#$%x' % v)
        mask = {'b': 0xFF, 'w': 0xFFFF}.get(sz, 0xFFFFFFFF)
        v = val & mask
        return '#%d' % v if v < 10 else '#$%x' % v

    def regbits(self, ins, bits):
        names = ['d%d' % i for i in range(8)] + ['a%d' % i for i in range(8)]
        out = []
        i = 0
        while i < 16:
            if bits & (1 << i):
                j = i
                while j + 1 < 16 and bits & (1 << (j + 1)) and (j + 1) != 8:
                    j += 1
                out.append(names[i] if i == j else '%s-%s' % (names[i], names[j]))
                i = j + 1
            else:
                i += 1
        return '/'.join(out)

    def a4ref(self, t):
        name = self.sym(t)
        if self.verify:
            return '(%s-LINKERDB)(a4)' % name
        return '%s(a4)' % name

    def fmt(self, ins):
        p = self.p
        mn = ins.mnemonic
        base = mn.split('.')[0]
        lay = ea_layout(ins)
        relocs = {r for r in range(ins.address + 2, ins.address + ins.size) if r in p.reloc}
        ops = []
        for i, op in enumerate(ins.operands):
            ea, n = lay[i]
            if op.type == M.M68K_OP_REG:
                ops.append(self.reg(ins, op.reg))
            elif op.type == M.M68K_OP_IMM:
                if n == 4 and ea in relocs:
                    ops.append('#' + self.sym(p.l(ea)))
                else:
                    ops.append(self.imm_str(ins, op, op.imm))
            elif op.type == M.M68K_OP_REG_BITS:
                ops.append(self.regbits(ins, op.register_bits))
            elif op.type == M.M68K_OP_BR_DISP:
                ops.append(self.sym(ins.address + 2 + op.br_disp.disp))
            elif op.type == M.M68K_OP_MEM:
                m = op.address_mode
                mem = op.mem
                if base == 'movem' and m in (3, 4, 5, 6, 7, 8):
                    # Capstone leaves base_reg empty for MOVEM: take it from the opword
                    br = 'a%d' % (p.w(ins.address) & 7)
                    br = 'sp' if br == 'a7' else br
                    if m == 3: ops.append('(%s)' % br)
                    elif m == 4: ops.append('(%s)+' % br)
                    elif m == 5: ops.append('-(%s)' % br)
                    elif m == 6:
                        d = s16(p.w(ea))
                        if br == 'a4' and p.in_data(A4BASE + d):
                            ops.append(self.a4ref(A4BASE + d))
                        else:
                            ops.append('%d(%s)' % (d, br))
                    else:
                        ext = p.w(ea); d = s8(ext)
                        xr = ('a' if ext & 0x8000 else 'd') + str((ext >> 12) & 7)
                        ops.append('%d(%s,%s.%s)' % (d, br, xr, 'l' if ext & 0x800 else 'w'))
                    continue
                if m in (3, 4, 5):
                    r = self.reg(ins, mem.base_reg or op.reg)
                    ops.append(('(%s)', '(%s)+', '-(%s)')[m - 3] % r)
                elif m == 6:
                    d = s16(p.w(ea))
                    if mem.base_reg == M.M68K_REG_A4 and p.in_data(A4BASE + d) and \
                            ins.address not in self.a4_general:
                        ops.append(self.a4ref(A4BASE + d))
                    else:
                        ops.append('%d(%s)' % (d, self.reg(ins, mem.base_reg)))
                elif m in (7, 8, 12, 13):
                    ext = p.w(ea)
                    d = s8(ext)
                    xr = ('a' if ext & 0x8000 else 'd') + str((ext >> 12) & 7)
                    xr = 'sp' if xr == 'a7' else xr
                    xs = 'l' if ext & 0x0800 else 'w'
                    if m in (12, 13):
                        ops.append('%s(pc,%s.%s)' % (self.sym(ea + d), xr, xs))
                    else:
                        ops.append('%d(%s,%s.%s)' % (d, self.reg(ins, mem.base_reg), xr, xs))
                elif m == 11:
                    ops.append('%s(pc)' % self.sym(ea + s16(p.w(ea))))
                elif m == 16:
                    v = s16(p.w(ea))
                    ops.append('(%s).w' % ('$%x' % v if v >= 0 else '-$%x' % -v))
                elif m == 17:
                    if ea in relocs:
                        ops.append(self.sym(p.l(ea)))
                    else:
                        ops.append('($%x).l' % p.l(ea))
                else:
                    raise ValueError('mode %d at %x' % (m, ins.address))
            else:
                raise ValueError('op type %d at %x' % (op.type, ins.address))
        # mnemonic normalisation
        if base in ('lea', 'pea'):
            mn = base
        if mn.endswith('.b') and (base.startswith('b') and base not in ('btst', 'bset', 'bclr', 'bchg')):
            mn = base + '.s'
        if base.startswith('db'):
            mn = base
        if base in ('jsr', 'jmp') or base in ('btst', 'bset', 'bclr', 'bchg'):
            mn = base
        return mn, ','.join(ops)

    # -- output ---------------------------------------------------------
    def label_targets(self):
        """first pass: collect every symbol so labels are emitted"""
        p = self.p
        for a, ins in p.insn.items():
            self.fmt(ins)
        for r in p.reloc:
            self.need_label.add(p.l(r))
        for f in p.funcs:
            if f in p.insn:
                self.need_label.add(f)
        for t, (b, n, tg) in p.jtabs.items():
            self.need_label.add(t); self.need_label.add(b)
            self.need_label.update(tg)
        for a, t in p.alv.items():
            self.need_label.add(a); self.need_label.add(t)
        # labels that fall inside an instruction (e.g. the PC base of a
        # jmp d8(pc,d0.w) switch) are defined relative to the instruction
        self.interior = {}
        for x in list(self.need_label):
            o = p.owner.get(x)
            if o is not None and o != x and o in p.insn:
                self.interior.setdefault(o, []).append(x)
                self.need_label.add(o)

    def emit(self, out):
        p = self.p
        # functions that reuse A4 as a general register: keep numeric offsets
        self.a4_general = set()
        for a, ins in p.insn.items():
            if ins.op_str.replace(' ', '').endswith(',a4') and not ins.mnemonic.startswith(('cmp', 'tst')):
                if a != 0x5a4ce:     # startup: lea _LinkerDB,a4
                    f = p.fn_of[a]
                    self.a4_general |= {x for x, g in p.fn_of.items() if g == f}
        self.label_targets()
        L = []
        w = L.append
        w('; Pools of Darkness (Amiga, SSI 1992) - reconstructed 68000 source')
        w('; generated by tools/emit.py from the original executable; see docs/')
        w('')
        if self.verify:
            w('LINKERDB\tequ\tDATA_START+$7ffe')
            w('_LinkerDB\tequ\tLINKERDB')
        else:
            w('\txref\t_LinkerDB')
        w('\tsection\ttext,code')
        w('')
        self.emit_code(w)
        w('')
        w('\tsection\t__MERGED,data')
        self.emit_data(w)
        w('')
        w('; hunk 2: 4 byte BSS hunk of the original (never referenced)')
        w('\tsection\tbss2,bss')
        w('\tds.l\t1')
        w('\tend')
        open(out, 'w').write('\n'.join(L) + '\n')

    def emit_code(self, w):
        p = self.p
        a = p.code.base
        end = p.cend
        while a < end:
            if a in p.insn:
                if a in p.funcs:
                    w('')
                    w(';' + '-' * 70)
                    callers = sorted(p.fn_of.get(x, x) for x in p.xrefs.get(a, ()))
                    tag = ' (unreferenced)' if a in p.dead else ''
                    w('; %s%s   [$%05x]' % (self.sym(a), tag, a))
                    if callers:
                        cs = sorted({self.sym(c) if c in p.funcs else '$%x' % c for c in callers})
                        w('; called from: ' + ', '.join(cs[:8]) + (' ...' if len(cs) > 8 else ''))
                    w(';' + '-' * 70)
                if a in self.need_label:
                    w('%s:' % self.sym(a))
                ins = p.insn[a]
                mn, ops = self.fmt(ins)
                w('\t%s\t%s' % (mn, ops) if ops else '\t%s' % mn)
                for x in self.interior.get(a, ()):
                    w('%s\tequ\t%s+%d' % (self.sym(x), self.sym(a), x - a))
                a += ins.size
            else:
                e = a
                while e < end and e not in p.insn:
                    e += 1
                self.emit_bytes(w, a, e, incode=True)
                a = e

    def emit_bytes(self, w, s, e, incode=False):
        """raw bytes [s,e) with labels and relocated longwords"""
        p = self.p
        a = s
        while a < e:
            if a in self.need_label:
                w('%s:' % self.sym(a))
            if a in p.reloc:
                w('\tdc.l\t%s' % self.sym(p.l(a)))
                a += 4
                continue
            if a in p.alv and not incode:
                w('\tjmp\t%s' % self.sym(p.alv[a]))
                a += 6
                continue
            if incode and a in p.jtabs:
                b, n, tg = p.jtabs[a]
                for i in range(n):
                    w('\tdc.w\t%s-%s' % (self.sym(tg[i]), self.sym(b)))
                a += 2 * n
                continue
            # run until next label / reloc / alv / end
            n = a + 1
            while n < e and n not in self.need_label and n not in p.reloc and \
                    not (n in p.alv and not incode) and not (incode and n in p.jtabs):
                n += 1
            self.emit_run(w, a, n)
            a = n

    def emit_run(self, w, s, e):
        p = self.p
        bs = p.b(s, e - s)
        i = 0
        while i < len(bs):
            # printable string?
            j = i
            while j < len(bs) and (32 <= bs[j] < 127) and bs[j] != 39:
                j += 1
            if j - i >= 4:
                txt = bs[i:j].decode('latin1')
                if j < len(bs) and bs[j] == 0:
                    w("\tdc.b\t'%s',0" % txt)
                    j += 1
                else:
                    w("\tdc.b\t'%s'" % txt)
                i = j
                continue
            chunk = bs[i:i + 16]
            # stop the hex chunk before a string starts
            k = 1
            while k < len(chunk):
                q = i + k
                r = q
                while r < len(bs) and 32 <= bs[r] < 127 and bs[r] != 39:
                    r += 1
                if r - q >= 4:
                    break
                k += 1
            chunk = bs[i:i + k]
            w('\tdc.b\t' + ','.join('$%02x' % c for c in chunk))
            i += k

    def emit_data(self, w):
        p = self.p
        d = p.data
        fs = d.filesize
        w('DATA_START:')
        self.emit_bytes(w, d.base, d.base + fs)
        bss_s, bss_e = d.base + fs, d.end
        if self.verify:
            w('; BSS part of the data hunk (zero filled for the round trip)')
            self.emit_bss(w, bss_s, bss_e, verify=True)
        else:
            w('')
            w('\tsection\t__MERGED,bss')
            self.emit_bss(w, bss_s, bss_e)

    def emit_bss(self, w, s, e, verify=False):
        labs = sorted(a for a in self.need_label if s <= a < e) + [e]
        a = s
        for nxt in labs:
            if nxt > a:
                w('\tds.b\t%d' % (nxt - a))
                a = nxt
            if nxt < e:
                w('%s:' % self.sym(nxt))
        # labels at/after the end (past-the-end pointers)
        for x in sorted(t for t in self.need_label if t >= e and self.p.in_data(t) is False and t >= self.p.data.base and t < self.p.data.base + 0x10000):
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('exe'); ap.add_argument('out')
    ap.add_argument('--names'); ap.add_argument('--verify-mode', action='store_true')
    a = ap.parse_args()
    p = disasm.analyse(a.exe)
    names = json.load(open(a.names)) if a.names else None
    Emitter(p, names, a.verify_mode).emit(a.out)


if __name__ == '__main__':
    main()

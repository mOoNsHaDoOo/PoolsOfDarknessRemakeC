#!/usr/bin/env python3
"""Split the program into assembler modules for the hybrid SAS/C build.

  asm/data.asm        the whole DATA hunk (initialised data, ALV thunks,
                      BSS) in original order; every label is exported
  asm/mNNNNN.asm      one file per original Lattice object module
                      (modules end with their block of string constants)

Functions listed in c_funcs.txt (one address per line) are left out of
the assembler modules: their C version in src/ is linked instead.

All global symbols get the C linker underscore (_FUN_1a2b4, _DAT_757a4)
so C code can refer to them as FUN_1a2b4 / DAT_757a4.

usage: modules.py EXE OUTDIR [--names names.json] [--cfuncs list] [--modmap out.json]
"""
import sys, os, json, argparse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
import emit
from disasm import A4BASE


class ModEmitter(emit.Emitter):
    def __init__(self, p, names, cfuncs):
        super().__init__(p, names, verify=False)
        self.cfuncs = cfuncs
        self.cur_refs = None
        self.defined = None
        self.pending = []
        self.cur_range = None
        self.extra_exports = set()
        self.name_pointed_strings()

    def name_pointed_strings(self):
        """data in the code hunk (strings) that only one named pointer of the
        data hunk points to takes that pointer's name + Str (TextShe ->
        TextSheStr) instead of LAB_xxxxx"""
        p = self.p
        owners = {}
        for r in p.reloc:
            if not p.in_data(r):
                continue
            t = p.l(r)
            if not p.in_code(t) or t in self.names or t in p.insn or t in p.funcs:
                continue
            owners.setdefault(t, set()).add(self.names.get(r))
        taken = set(self.names.values())
        for t, o in owners.items():
            if len(o) == 1 and None not in o:
                n = next(iter(o)) + 'Str'
                if n not in taken:
                    self.names[t] = n
                    taken.add(n)
        # pointers inside a named table: TableStr<index> (4-byte entries)
        import bisect, glob, re
        arrays = set()                  # names the C code declares as arrays
        root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
        for f in glob.glob(os.path.join(root, 'src', '*.c')) + glob.glob(os.path.join(root, 'include', '*.h')):
            for m in re.finditer(r'^extern\b[^;(]*?\b(\w+)\s*\[[^\]]*\]\s*;', open(f, encoding='latin-1').read(), re.M):
                arrays.add(m.group(1))
        bases = sorted(a for a in self.names if p.in_data(a) and self.names[a] in arrays)
        slot = {}
        for r in p.reloc:
            if not p.in_data(r):
                continue
            t = p.l(r)
            if t in self.names or not p.in_code(t) or t in p.insn or t in p.funcs:
                continue
            i = bisect.bisect_right(bases, r) - 1
            if i < 0 or (r - bases[i]) % 4 or bases[i] not in p.reloc:
                continue
            # a table of pointers only: every name between its start and r
            # must be a pointer slot of it too
            if any(a not in p.reloc for a in self.names if bases[i] < a <= r and p.in_data(a)):
                continue
            slot.setdefault(t, set()).add((bases[i], (r - bases[i]) // 4))
        for t, o in sorted(slot.items()):
            if len(o) != 1:
                continue
            b, k = next(iter(o))
            n = '%sStr%d' % (self.names[b], k)
            if n not in taken:
                self.names[t] = n
                taken.add(n)

    def name(self, a):
        """symbol text without recording a reference (for comments)"""
        r = self.cur_refs
        self.cur_refs = None
        try:
            return self.sym(a)
        finally:
            self.cur_refs = r

    def sym(self, a):
        s = super().sym(a)
        if self.cur_refs is not None:
            self.cur_refs.add(a)
        if s == '_LinkerDB' or s.startswith('_'):
            return s
        return '_' + s

    def fmt(self, ins):
        mn, ops = super().fmt(ins)
        if self.cur_range is None:
            return mn, ops
        s, e = self.cur_range
        if mn.endswith('.s'):
            mn = mn[:-2] + '.w'   # sizes change in the modular build: always word branches
        for i, kind, t in self.p.op_refs(ins):
            if kind in ('pc', 'br') and (not (s <= t < e) or t in self.cfuncs):
                nm = self.sym(t)
                if kind == 'pc':
                    ops = ops.replace(nm + '(pc)', nm)
                elif mn.split('.')[0] in ('bsr', 'bra'):
                    mn = 'jsr' if mn.startswith('bsr') else 'jmp'
        return mn, ops

    def comment(self, ins):
        """end-of-line comment: AmigaOS call or real target of an ALV call"""
        lc = self.libcalls.get(hex(ins.address))
        if lc:
            lib, name, off = lc
            ent = self.lvo.get(lib, {}).get(str(off))
            args = ''
            if ent and ent[1]:
                args = ', '.join('%s:%s' % x for x in zip(ent[1].split(','), ent[2].replace(',', '/').split('/')))
            libname = {'_SysBase': 'exec', '_DOSBase': 'dos', '_GfxBase': 'graphics',
                       '_IntuitionBase': 'intuition'}.get(lib, lib)
            return '%s.library %s(%s)' % (libname, name, args)
        if ins.mnemonic in ('jsr', 'jmp'):
            for i, k, t in self.p.op_refs(ins):
                if k == 'a4' and t in self.p.alv:
                    return 'far call -> %s' % self.name(self.p.alv[t])
        return None

    # record the labels a module defines
    def deflabel(self, w, a):
        w('%s:' % self.sym(a))
        if self.defined is not None:
            self.defined.add(a)
            self.cur_refs.discard(a)

    def func_extent(self, f):
        """[f, end): the instructions of f, its switch tables and padding"""
        p = self.p
        a = f
        while a < p.cend:
            o = p.owner.get(a)
            if o is None:
                if p.b(a, 2) == b'\0\0' and (a + 2) not in self.need_label:
                    a += 2
                    continue
                break
            if o in p.insn and p.fn_of.get(o) == f:
                a = o + p.insn[o].size
                continue
            if o in p.jtabs:
                a = o + 2 * p.jtabs[o][1]
                continue
            break
        return a

    def emit_range(self, w, s, e):
        p = self.p
        a = s
        while a < e:
            if a in p.funcs and a in p.insn and a in self.cfuncs:
                end = self.func_extent(a)
                w('')
                w('; %s [$%05x-$%05x] is implemented in C (src/)' % (self.name(a), a, end))
                self.cur_refs.add(a)
                a = end
                continue
            if a in p.insn:
                if a in p.funcs:
                    w('')
                    w(';' + '-' * 70)
                    callers = sorted({p.fn_of.get(x, x) for x in p.xrefs.get(a, ())})
                    tag = ' (unreferenced)' if a in p.dead else ''
                    w('; %s%s   [$%05x]' % (self.name(a), tag, a))
                    if callers:
                        cs = sorted({self.name(c) if c in p.funcs else '$%x' % c for c in callers})
                        w('; called from: ' + ', '.join(cs[:8]) + (' ...' if len(cs) > 8 else ''))
                    fr = self.frames.get(hex(a))
                    if fr:
                        ps = ', '.join('%d(sp) %s' % (o + 4, k if k != 'gap' else 'word (unused)')
                                       for o, sz, k in fr['params'])
                        w('; stack parameters: ' + (ps or 'none'))
                    w(';' + '-' * 70)
                if a in self.need_label:
                    self.deflabel(w, a)
                ins = p.insn[a]
                mn, ops = self.fmt(ins)
                line = '\t%s\t%s' % (mn, ops) if ops else '\t%s' % mn
                c = self.comment(ins)
                if c:
                    line = '%-40s; %s' % (line, c)
                w(line)
                for x in self.interior.get(a, ()):
                    w('%s\tequ\t%s+%d' % (self.sym(x), self.sym(a), x - a))
                    self.defined.add(x); self.cur_refs.discard(x)
                a += ins.size
            else:
                n = a
                while n < e and n not in p.insn:
                    n += 1
                self.emit_bytes(w, a, n, incode=True)
                a = n

    def emit_bytes(self, w, s, e, incode=False):
        # same as Emitter.emit_bytes but labels go through deflabel()
        p = self.p
        a = s
        while a < e:
            if a in self.need_label:
                self.deflabel(w, a)
            if a in p.reloc or (a in p.alv and not incode):
                n = 4 if a in p.reloc else 6
                inner = [x for x in range(a + 1, a + n) if x in self.need_label]
                if inner and a not in self.need_label:
                    self.deflabel(w, a)
                if n == 4:
                    w('\tdc.l\t%s' % self.sym(p.l(a)))
                else:
                    w('\tjmp\t%s' % self.sym(p.alv[a]))
                for x in inner:      # label inside a pointer (C reads one word of it)
                    w('%s\tequ\t%s+%d' % (self.sym(x), self.sym(a), x - a))
                    self.defined.add(x); self.cur_refs.discard(x)
                a += n
                continue
            if incode and a in p.jtabs:
                b, n, tg = p.jtabs[a]
                for i in range(n):
                    w('\tdc.w\t%s-%s' % (self.sym(tg[i]), self.sym(b)))
                a += 2 * n
                continue
            n = a + 1
            while n < e and n not in self.need_label and n not in p.reloc and \
                    not (n in p.alv and not incode) and not (incode and n in p.jtabs):
                n += 1
            self.emit_run(w, a, n)
            a = n

    def emit_bss(self, w, s, e, verify=False):
        labs = sorted(a for a in self.need_label if s <= a < e) + [e]
        a = s
        for nxt in labs:
            if nxt > a:
                w('\tds.b\t%d' % (nxt - a))
                a = nxt
            if nxt < e:
                self.deflabel(w, nxt)

    def emit_text_tail(self, w, t):
        """A text at the end of a code module whose terminating zero is not in
        the module: the original reads it on into the code of the next module
        (BodyExitText: 'E' then the bytes of 'moveq #$69,d4; moveq #0,d2').
        The linker puts alignment between modules, so the bytes the original
        reads are copied here, up to and including the zero."""
        p = self.p
        if p.b(t - 1, 1)[0] in (0,) or (t - 1) in p.insn:
            return
        lab = max((x for x in self.need_label if x < t), default=None)
        if lab is None or (t - lab) > 64 or any(a in p.insn for a in range(lab, t)):
            return
        if not all(32 <= c < 127 for c in p.b(lab, t - lab)):
            return
        tail = []
        a = t
        while len(tail) < 16:
            c = p.b(a, 1)[0]
            tail.append(c)
            a += 1
            if c == 0:
                break
        else:
            return
        w('; the text goes on into the next module in the original: the same bytes')
        w('\tdc.b\t' + ','.join('$%02x' % c for c in tail))

    def module(self, path, title, body_fn):
        self.cur_refs = set(); self.defined = set()
        body = []
        body_fn(body.append)
        refs = {a for a in self.cur_refs if a not in self.defined and a != A4BASE}
        self.pending.append((path, title, set(self.defined), refs, A4BASE in self.cur_refs, body))
        self.cur_refs = None; self.defined = None

    def finish(self):
        """write all modules; export only what other modules use"""
        used = set(self.extra_exports)
        for path, title, defined, refs, db, body in self.pending:
            used |= refs
        for path, title, defined, refs, db, body in self.pending:
            xdefs = {a for a in defined if a in used or a in self.p.funcs}
            self.write(path, title, xdefs, refs, db, self.drop_dead_labels(body, defined - xdefs))

    def drop_dead_labels(self, body, local):
        """leave out the unnamed data labels (DAT_xxxxx) that nothing refers
        to: the original code that used them is in C now, and they would only
        split the tables they fall in"""
        text = '\n'.join(body)
        dead = set()
        for a in local:
            s = self.sym(a)
            if s.startswith('_DAT_') and text.count(s) == 1:
                dead.add(s + ':')
        return [l for l in body if l not in dead]

    def write(self, path, title, xdefs, refs, db, body):
        H = []
        H.append('; ' + title)
        H.append('; Pools of Darkness (Amiga, SSI 1992) - reconstructed source')
        H.append('; generated by tools/modules.py; assemble with SAS/C asm (see Makefile)')
        H.append('')
        H.append('\tinclude\t"pod.i"')
        H.append('')
        for a in sorted(xdefs):
            H.append('\txdef\t%s' % self.sym(a))
        for a in sorted(refs):
            H.append('\txref\t%s' % self.sym(a))
        if db:
            H.append('\txref\t_LinkerDB')
        H.append('')
        text = '\n'.join(H + body + ['', '\tend', ''])
        if not (os.path.exists(path) and open(path).read() == text):   # make rebuilds only what changed
            open(path, 'w').write(text)


def module_bounds(p):
    """start addresses of the original object modules: a function preceded
    by a block of string constants starts a new module"""
    fl = sorted(f for f in p.funcs if f in p.insn)
    starts = [p.code.base]
    for f in fl[1:]:
        a = f - 1
        n = 0
        while a >= p.code.base and a not in p.insn and p.owner.get(a) is None:
            a -= 1
            n += 1
        gap = p.b(f - n, n)
        if n >= 4 and gap.strip(b'\0'):
            k = 0; best = 0
            for c in gap:
                k = k + 1 if 32 <= c < 127 else 0
                best = max(best, k)
            if best >= 4:
                starts.append(f)
    return starts


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('exe'); ap.add_argument('outdir')
    ap.add_argument('--names'); ap.add_argument('--cfuncs'); ap.add_argument('--modmap')
    a = ap.parse_args()
    p = disasm.analyse(a.exe)
    names = json.load(open(a.names)) if a.names and os.path.exists(a.names) else {}
    cf = set()
    if a.cfuncs and os.path.exists(a.cfuncs):
        for l in open(a.cfuncs):
            l = l.split('#')[0].strip()
            if l:
                cf.add(int(l.split()[0], 16))
    e = ModEmitter(p, names, cf)
    e.a4_general = set()
    for x, ins in p.insn.items():
        if ins.op_str.replace(' ', '').endswith(',a4') and not ins.mnemonic.startswith(('cmp', 'tst')):
            if x != 0x5a4ce:
                f = p.fn_of[x]
                e.a4_general |= {y for y, g in p.fn_of.items() if g == f}
    root = os.path.dirname(os.path.abspath(__file__)) + '/..'
    e.frames = json.load(open(os.path.join(root, 'build/frames.json')))
    e.libcalls = json.load(open(os.path.join(root, 'build/libcalls.json')))
    e.lvo = json.load(open(os.path.join(root, 'tools/lvo.json')))
    e.label_targets()
    cl = os.path.join(os.path.dirname(a.outdir.rstrip('/')) or '.', 'build', 'c_labels.txt')
    if os.path.exists(cl):          # objects the C code refers to need a label
        for l in open(cl):
            if l.strip():
                e.need_label.add(int(l, 16))
                e.extra_exports.add(int(l, 16))
    os.makedirs(a.outdir, exist_ok=True)
    starts = module_bounds(p)
    # SAS asm has a limited external symbol table: split modules with too
    # many labels at data (string) boundaries, outside any function
    MAXL = 150
    ext = []
    bnd = starts + [p.cend]
    for s0, t0 in zip(bnd, bnd[1:]):
        ext.append(s0)
        labs = sorted(x for x in e.need_label if s0 <= x < t0)
        if len(labs) <= MAXL:
            continue
        cnt = 0
        for x in labs:
            cnt += 1
            if cnt >= MAXL and x % 2 == 0 and x not in p.insn and p.owner.get(x) is None and x != s0:
                ext.append(x)
                cnt = 0
    starts = sorted(set(ext)) + [p.cend]
    mods = []
    for s, t in zip(starts, starts[1:]):
        name = 'm%05x' % s
        fns = [f for f in sorted(p.funcs) if s <= f < t and f in p.insn]
        mods.append({'name': name, 'start': hex(s), 'end': hex(t), 'functions': [hex(f) for f in fns]})
        e.module(os.path.join(a.outdir, name + '.asm'),
                 'module %s: code $%05x-$%05x, %d functions' % (name, s, t, len(fns)),
                 lambda w, s=s, t=t: (setattr(e, 'cur_range', (s, t)), w('\tsection\ttext,code'),
                                      e.emit_range(w, s, t), e.emit_text_tail(w, t),
                                      setattr(e, 'cur_range', None)))
    d = p.data
    # DATA hunk split into consecutive __MERGED pieces (cut only at 4-byte
    # aligned label addresses so slink adds no padding between pieces)
    def cuts(lo, hi):
        # weight: defined labels + outgoing references (relocated pointers)
        ev = sorted([(x, 1) for x in e.need_label if lo <= x < hi] +
                    [(x, 1) for x in p.reloc if lo <= x < hi])
        out = [lo]; cnt = 0
        for x, w_ in ev:
            cnt += w_
            inside = any((x - k) in p.reloc for k in (1, 2, 3)) or \
                any((x - k) in p.alv for k in range(1, 6))
            if cnt >= 120 and (x - d.base) % 4 == 0 and x > out[-1] and x in e.need_label and not inside:
                out.append(x); cnt = 0
        return out + [hi]
    k = 0
    dc = cuts(d.base, d.base + d.filesize)
    for lo, hi in zip(dc, dc[1:]):
        e.module(os.path.join(a.outdir, 'data%02d.asm' % k), 'DATA hunk $%05x-$%05x (initialised)' % (lo, hi),
                 lambda w, lo=lo, hi=hi: (w('\tsection\t__MERGED,data'), e.emit_bytes(w, lo, hi)))
        k += 1
    bc = cuts(d.base + d.filesize, d.end)
    for lo, hi in zip(bc, bc[1:]):
        e.module(os.path.join(a.outdir, 'data%02d.asm' % k), 'DATA hunk $%05x-$%05x (BSS)' % (lo, hi),
                 lambda w, lo=lo, hi=hi: (w('\tsection\t__MERGED,bss'), e.emit_bss(w, lo, hi)))
        k += 1
    e.module(os.path.join(a.outdir, 'data%02d.asm' % k), 'hunk 2 of the original: 4 byte BSS, never referenced',
             lambda w: (w('\tsection\tbss2,bss'), w('\tds.l\t1')))
    e.finish()
    if a.modmap:
        json.dump(mods, open(a.modmap, 'w'), indent=1)
    print('modules', len(mods), 'C functions', len(cf))


if __name__ == '__main__':
    main()

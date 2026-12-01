#!/usr/bin/env python3
"""Collect everything Ghidra needs for a good decompilation and write it
as a simple line file read by tools/ghidra/PodApply.java:

  FUNC  addr name retsize psize psize ...     (stack parameters, push order)
  ALV   addr target                          (jmp thunk in DATA)
  LIBFN addr name lib retreg reg:pname ...     (fake entry for a library LVO)
  LIBCALL site libfn_addr                    (call override for jsr -n(a6))
  GLOBAL addr name type                      (library base pointers etc.)

Return sizes come from how callers use D0 after the call.
Library calls: A6 is tracked back to the last MOVEA.L <base>,A6 in the
same function; the base global is mapped to its library by tools/libbases.

usage: sigs.py EXE frames.json lvo.json names.json OUT.txt OUT_libcalls.json
"""
import sys, os, re, json, collections
from capstone import m68k as M
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
from disasm import s16, ea_layout

LIBBASES = {          # data address -> (base symbol, lvo table key)
    0x77f94: ('SysBase', '_SysBase'),
    0x77f82: ('DOSBase', '_DOSBase'),
    0x77fb2: ('DOSBase2', '_DOSBase'),
    0x738da: ('GfxBase', '_GfxBase'),
    0x738de: ('IntuitionBase', '_IntuitionBase'),
}
LIBADDR = {'_SysBase': 0x200000, '_DOSBase': 0x201000, '_GfxBase': 0x202000,
           '_IntuitionBase': 0x203000, '_DiskfontBase': 0x204000}


def ret_size_after_call(p, a):
    """size with which D0 is read after the call at a (0 if never)"""
    ins = p.insn[a]
    x = a + ins.size
    for _ in range(8):
        i = p.insn.get(x)
        if i is None:
            return None
        mn = i.mnemonic
        base = mn.split('.')[0]
        ops = list(i.operands)
        sz = {'b': 1, 'w': 2, 'l': 4}.get(mn.split('.')[-1], 4) if '.' in mn else 4
        reads_d0 = writes_d0 = False
        for k, op in enumerate(ops):
            if op.type == M.M68K_OP_REG and op.reg == M.M68K_REG_D0:
                last = k == len(ops) - 1
                if not last or base in ('tst', 'cmp', 'cmpi', 'btst', 'add', 'sub', 'and', 'or',
                                        'addq', 'subq', 'ext', 'swap', 'neg', 'not', 'lsl', 'lsr',
                                        'asl', 'asr', 'mulu', 'muls', 'divu', 'divs', 'eor', 'eori',
                                        'andi', 'ori', 'addi', 'subi', 'roxl', 'roxr'):
                    if base == 'ext':
                        return 2 if mn.endswith('.l') else 1
                    reads_d0 = True
                else:
                    writes_d0 = True
            if op.type == M.M68K_OP_MEM and op.address_mode in (7, 8):
                ext = p.w(ea_layout(i)[k][0])
                if (ext >> 12) == 0:          # d0 as index register
                    return 4 if ext & 0x800 else 2
        if reads_d0:
            return sz
        if writes_d0 and base not in ('cmp',):
            return 0
        if base in ('bsr', 'jsr', 'rts', 'bra', 'jmp') or base.startswith('db'):
            return 0 if base in ('bsr', 'jsr') else None
        if base.startswith('b') and base not in ('btst', 'bset', 'bclr', 'bchg'):
            return None
        x += i.size
    return None


def popped_after_call(p, site):
    """argument bytes removed from the stack by the caller after the call"""
    x = site + p.insn[site].size
    for _ in range(6):
        i = p.insn.get(x)
        if i is None:
            return None
        m, o = i.mnemonic, i.op_str.replace(' ', '')
        mm = re.match(r'#\$?([0-9a-f]+),(?:sp|a7)$', o)
        if m.startswith('addq') and mm:
            return int(mm.group(1), 16)
        mm = re.match(r'\$?([0-9a-f]+)\((?:sp|a7)\),(?:sp|a7)$', o)
        if m.startswith('lea') and mm:
            return int(mm.group(1), 16)
        b = m.split('.')[0]
        if b in ('jsr', 'bsr', 'rts', 'bra', 'jmp') or (b.startswith('b') and b not in ('btst', 'bset', 'bclr', 'bchg')):
            return 0
        x += i.size
    return 0


def callee_ret_size(p, f):
    """size of the last write to D0 before each RTS of function f (0 if a
    path returns without setting D0 just before)"""
    sizes = []
    for a, fn in p.fn_of.items():
        if fn != f or not p.insn[a].mnemonic == 'rts':
            continue
        x = a
        found = 0
        for _ in range(6):
            prev = p.owner.get(x - 2)
            # walk back to the previous instruction
            cand = [y for y in (x - 2, x - 4, x - 6, x - 8, x - 10) if y in p.insn and y + p.insn[y].size == x]
            if not cand:
                break
            x = cand[0]
            i = p.insn[x]
            base = i.mnemonic.split('.')[0]
            ops = list(i.operands)
            if ops and ops[-1].type == M.M68K_OP_REG and ops[-1].reg == M.M68K_REG_D0 and \
                    base not in ('tst', 'cmp', 'cmpi', 'btst'):
                found = {'b': 1, 'w': 2, 'l': 4}.get(i.mnemonic.split('.')[-1], 4) if '.' in i.mnemonic else 4
                if base == 'moveq':
                    found = 4
                if base == 'ext':
                    found = 2 if i.mnemonic.endswith('.w') else 4
                # moveq #0,d0 / move.b x,d0: the byte is zero-extended to 32 bits
                if found < 4 and base == 'move':
                    pc = [y for y in (x - 2, x - 4) if y in p.insn and y + p.insn[y].size == x]
                    if pc and p.insn[pc[0]].mnemonic == 'moveq' and p.insn[pc[0]].op_str.replace(' ', '') in ('#0,d0', '#$0,d0'):
                        found = 4
                break
            if base in ('movem', 'unlk', 'lea', 'addq', 'move') and not any(
                    o.type == M.M68K_OP_REG and o.reg == M.M68K_REG_D0 for o in ops):
                continue
            break
        sizes.append(found)
    if sizes and all(sizes):
        return min(sizes)
    return 0


# runtime helpers with register arguments (see tools/names_evidence.json)
REGFUNCS = {0x5a91a: 'LongMul', 0x5aac2: 'LongDivS', 0x5aaea: 'LongModS',
            0x5ab04: 'LongModU', 0x5ab10: 'LongDivU',
            0x5b84a: 'SndLongDivS', 0x5b86c: 'SndLongModU', 0x5b872: 'SndLongDivU',
            0x5b8c6: 'SndLongMul'}


def main():
    exe, frf, lvof, namesf, out, outlib = sys.argv[1:7]
    p = disasm.analyse(exe)
    frames = json.load(open(frf))
    lvo = json.load(open(lvof))
    names = {int(k, 16): v for k, v in json.load(open(namesf)).items()} if os.path.exists(namesf) else {}
    rets = collections.defaultdict(collections.Counter)
    for f, fr in frames.items():
        for site, callee, d in fr['calls']:
            if callee:
                r = ret_size_after_call(p, int(site, 16))
                if r is not None:
                    rets[int(callee, 16)][r] += 1
    # bytes popped by the caller after each call (Lattice: caller pops)
    pops = collections.defaultdict(collections.Counter)
    for f, fr in frames.items():
        for site, callee, d in fr['calls']:
            if callee:
                pops[int(callee, 16)][popped_after_call(p, int(site, 16))] += 1
    L = []
    for f, fr in sorted(frames.items(), key=lambda x: int(x[0], 16)):
        fa = int(f, 16)
        rc = rets.get(fa)
        r = 0
        if rc:
            nz = {k: v for k, v in rc.items() if k}
            if nz:
                r = max(nz, key=lambda k: (nz[k], k))
        if r == 0:
            r = callee_ret_size(p, fa)
            if r == 4 and rc:
                r = 4
        elif rc and max(rc) > r and fa < 0x5a000:
            # some callers read D0 wider than most do: if the function
            # really returns the wider value (word, or zero-extended byte),
            # declare it so, otherwise those callers see 'extraout' bytes
            cr = callee_ret_size(p, fa)
            if cr >= max(rc):
                r = max(rc)
        name = names.get(fa, 'FUN_%05x' % fa)
        ps = fr['params']
        va = ''
        if len(ps) >= 2 and ps[-1][2] == 'addr' and sum(1 for x in ps if x[2] == 'addr') == 1:
            # the address of the last parameter is taken: va_start of a
            # variadic function (printf family): fixed part only + '...'
            ps = ps[:-1]
            va = ' ...'
        # callers popping different amounts of arguments (e.g. a message
        # forwarder called with 2, 3 or 4 words): variadic, fixed part =
        # the parameters every caller pushes
        pp = [x for x in pops.get(fa, {}) if x]
        if not va and len(set(pp)) > 1 and min(pp) < sum(s for o, s, k in ps):
            keep, tot = [], 0
            for x in ps:
                if tot + x[1] > min(pp):
                    break
                keep.append(x); tot += x[1]
            ps, va = keep, ' ...'
        L.append('FUNC 0x%x %s %d %s%s' % (fa, name, r, ' '.join((str(s) + ('p' if k == 'ptr' else '')) for o, s, k in ps), va))
    for a, t in sorted(p.alv.items()):
        L.append('ALV 0x%x 0x%x' % (a, t))
    # switch tables known to the disassembler: jump table overrides
    for tab, (b, n, tg) in sorted(p.jtabs.items()):
        j = p.owner.get(b)
        if j in p.insn:
            L.append('JTAB 0x%x %s' % (j, ' '.join('0x%x' % t for t in tg)))
    # calls through ALV thunks: override to the real target
    for a in sorted(p.insn):
        i = p.insn[a]
        if i.mnemonic in ('jsr', 'jmp'):
            for k, kind, t in p.op_refs(i):
                if kind == 'a4' and t in p.alv:
                    L.append('CALL 0x%x 0x%x' % (a, p.alv[t]))
    # library calls
    used = {}
    libcalls = {}
    for f in sorted(p.funcs):
        if f not in p.insn:
            continue
    last = {}
    for a in sorted(p.insn):
        i = p.insn[a]
        fn = p.fn_of.get(a)
        s = i.op_str.replace(' ', '')
        if i.mnemonic.startswith('movea.l') and s.endswith(',a6'):
            src = None
            for k, kind, t in p.op_refs(i):
                if kind == 'a4':
                    src = t
            if src is None:
                for r in range(a + 2, a + i.size):
                    if r in p.reloc:
                        src = p.l(r)
            if s.startswith('$4.w') or s.startswith('($4).w'):
                src = 0x77f94
            last[fn] = src
        elif i.mnemonic == 'jsr' and s.endswith('(a6)') and not s.startswith('('):
            off = s16(p.w(a + 2))
            base = LIBBASES.get(last.get(fn))
            if base:
                lib = base[1]
                ent = lvo.get(lib, {}).get(str(off))
                if ent:
                    fa = LIBADDR[lib] + (-off)
                    used[fa] = (ent, lib)
                    libcalls[a] = (lib, ent[0], off)
                    L.append('LIBCALL 0x%x 0x%x' % (a, fa))
    for fa, (ent, lib) in sorted(used.items()):
        nm, args, regs = ent
        pr = []
        if args:
            for an, rg in zip(args.split(','), regs.replace(',', '/').split('/')):
                pr.append('%s:%s' % (rg.strip(), an.strip()))
        L.append('LIBFN 0x%x %s %s D0 %s' % (fa, nm, lib, ' '.join(pr)))
    # runtime arithmetic helpers: arguments in D0/D1, result in D0 (Lattice
    # __CXD33 & co.); declared with register storage so that Ghidra shows
    # their operands; tools/ghidra2c.py turns the calls into C operators
    L = [l for l in L if not (l.startswith('FUNC ') and int(l.split()[1], 16) in REGFUNCS)]
    for fa, nm in sorted(REGFUNCS.items()):
        L.append('LIBFN 0x%x %s runtime D0 D0:a D1:b' % (fa, nm))
    for a, (nm, lib) in LIBBASES.items():
        L.append('GLOBAL 0x%x %s ptr' % (a, nm))
    open(out, 'w').write('\n'.join(L) + '\n')
    json.dump({hex(k): v for k, v in sorted(libcalls.items())}, open(outlib, 'w'), indent=0)
    print('FUNC', len(frames), 'ALV', len(p.alv), 'LIBFN', len(used), 'LIBCALL', len(libcalls),
          'ret sizes', collections.Counter(int(l.split()[3]) for l in L if l.startswith('FUNC')))


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Turn the Ghidra decompilation (build/ghidra_full/c) into C89 source for
SAS/C 6.58 (SHORTINTEGERS: int is 16 bits, like Lattice -w in the original).

Generates
  include/pod_types.h    explicit-size types and Ghidra helper macros
  include/pod_lib13.h    AmigaOS 1.3 library prototypes + #pragma libcall,
                         generated from the NDK 1.3 .fd files
  include/pod_protos.h   prototypes of every game function
  include/pod_globals.h  extern declarations of the DATA hunk objects
  src/<name>.c           the converted functions, grouped by original module;
                         <name> from tools/file_names.json (gen_file_names.py)
  include/<name>.h       prototypes of the functions of each module
  c_funcs.txt            functions now taken from C (asm/ leaves them out)

A function is converted only when its decompilation is free of artefacts
that mean "Ghidra could not model this" (unaffected registers, inputs in
registers, unrecovered jump tables, ...) and it is a normal stack-ABI
function.  Everything else stays in assembler.

usage: ghidra2c.py  (paths are fixed relative to the repository)
"""
import textwrap, sys, os, re, json, glob, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tidy_c import tidy, string_comments, effect_constants

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GH = os.path.join(ROOT, 'build/ghidra_full')
sys.path.insert(0, os.path.join(ROOT, 'tools'))

STRUCTS = tuple(x['name'] for x in json.load(open(os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools/structs.json')))['structs'])
EFNAMES = {v: d for d, v, doc in json.load(open(os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools/structs.json'))).get('defines', [])
    if d.startswith('EF_')}
GMNAMES = {v: d for d, v, doc in json.load(open(os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools/structs.json'))).get('defines', [])
    if d.startswith('GM_')}
REJECT = [r'\bin_[A-Za-z0-9]', r'\bunaff_(?:D[01]|A[4-7]|[a-z])', r'\bextraout_', r'halt_baddata', r'decompilation failed',
          r'Could not recover', r'indirect jump', r'undefined8', r'longlong', r'\bfloat\b',
          r'\bdouble\b', r'\bin_stack', r'Bad instruction', r'__return_storage_ptr__',
          r'\bSUB[0-9]{2}\b', r'\bZEXT', r'\bSEXT', r'POPCOUNT', r'LZCOUNT', r'\bCARRY[0-9]',
          r'\bSCARRY', r'\bSBORROW', r'WARNING: Could not', r'\bswi\(', r'\btrap\(', r'Supervisor',
          r'unknown', r'<', r'\(ram,',
          # arrays of structs on the stack: no headroom can be given safely
          r'(?m)^\s+(?:%s) \w+ \[\d+\];' % '|'.join(STRUCTS)]
# '<' rejects stray template-ish artefacts; real comparisons are kept: see below
# unaff_D2..D7/A2/A3: a callee-saved register Ghidra sees read before it is
# set on some path -- a local that may be uninitialised (often only on paths
# where it is not used); kept, the differential test (random registers)
# catches a function that really depends on the caller's value.  unaff_D0/D1
# (a value passed in a scratch register) and A4-A7 stay rejected.

TYPEMAP = [
    (r'\bundefined1\b', 'UBYTE'), (r'\bundefined2\b', 'UWORD'), (r'\bundefined4\b', 'ULONG'),
    (r'\bundefined\b', 'UBYTE'), (r'\bbyte\b', 'UBYTE'), (r'\buchar\b', 'UBYTE'),
    (r'\bushort\b', 'UWORD'), (r'\bshort\b', 'WORD'), (r'\buint\b', 'UWORD'), (r'\bint\b', 'WORD'),
    (r'\bulong\b', 'ULONG'), (r'\blong\b', 'LONG'), (r'\bbool\b', 'UBYTE'), (r'\bchar\b', 'BYTE'),
    (r'\bcode\b', 'CODE'), (r'\bdword\b', 'ULONG'), (r'\bword\b', 'UWORD'),
    (r'\bsbyte\b', 'BYTE'), (r'\bint3\b', 'LONG'), (r'\buint3\b', 'ULONG'),
]


# runtime arithmetic helpers (register arguments D0/D1, declared by
# tools/sigs.py): their calls become C operators, compiled by SAS/C with its
# own library routines
ARITH = {'LongMul': ('LONG', '*'), 'LongDivS': ('LONG', '/'), 'LongModS': ('LONG', '%'),
         'LongDivU': ('ULONG', '/'), 'LongModU': ('ULONG', '%'),
         'SndLongMul': ('LONG', '*'), 'SndLongDivS': ('LONG', '/'),
         'SndLongDivU': ('ULONG', '/'), 'SndLongModU': ('ULONG', '%')}


def arith_ops(c):
    rx = re.compile(r'\b(%s)\(' % '|'.join(ARITH))
    while True:
        m = rx.search(c)
        if not m:
            return c
        j, depth, args, st = m.end(), 0, [], m.end()
        while j < len(c):
            ch = c[j]
            if ch in '([':
                depth += 1
            elif ch in ')]':
                if depth == 0:
                    break
                depth -= 1
            elif ch == ',' and depth == 0:
                args.append(c[st:j].strip()); st = j + 1
            j += 1
        args.append(c[st:j].strip())
        ty, op = ARITH[m.group(1)]
        if len(args) != 2 or not all(args):
            return c                 # unexpected form: leave it (SAS/C rejects it)
        c = c[:m.start()] + '((%s)(%s) %s (%s)(%s))' % (ty, args[0], op, ty, args[1]) + c[j + 1:]



def split_args(c, start):
    """arguments of the call whose '(' is at c[start - 1]: (list, end index)"""
    j, depth, args, st = start, 0, [], start
    while j < len(c):
        ch = c[j]
        if ch in '([':
            depth += 1
        elif ch in ')]':
            if depth == 0:
                break
            depth -= 1
        elif ch == ',' and depth == 0:
            args.append(c[st:j]); st = j + 1
        j += 1
    args.append(c[st:j])
    return args, j


def join_split_pointers(c, varnames, is_addr):
    """variadic calls: Ghidra types the extra arguments as 16-bit words and
    shows a pointer pushed with pea as two words (hi, lo); join them back
    when hi:lo is an address of the program (is_addr gives its C name)"""
    if not varnames:
        return c
    rx = re.compile(r'\b(%s)\(' % '|'.join(map(re.escape, sorted(varnames))))
    pos = 0
    while True:
        m = rx.search(c, pos)
        if not m:
            return c
        args, end = split_args(c, m.end())
        out, i, changed = [], 0, False
        nfixed = varnames[m.group(1)]
        while i < len(args):
            a0 = args[i].strip()
            if i >= nfixed and i + 1 < len(args) and re.fullmatch(r'[1-7]', a0) and \
                    re.fullmatch(r'0x[0-9a-f]{1,4}|\d+', args[i + 1].strip()):
                v = (int(a0) << 16) | int(args[i + 1].strip(), 0)
                nm = is_addr(v)
                if nm:
                    out.append('(LONG)' + nm); i += 2; changed = True
                    continue
            out.append(args[i]); i += 1
        if changed:
            c = c[:m.end()] + ','.join(out) + c[end:]
        pos = m.end()


def split_struct(body):
    """True when the address of a local variable is passed to another
    function while other locals lie just above it in the original frame:
    the callee probably fills a structure that Ghidra split into separate
    variables, whose relative layout SAS/C does not preserve."""
    offs = {int(m, 16) for m in re.findall(r'\b(?:local|auStack|abStack|acStack|uStack)_([0-9a-f]+)\b', body)}
    # local arrays are passed by address implicitly
    for m in re.finditer(r'\b(?:local|auStack|abStack|acStack)_([0-9a-f]+)\s*\[', body):
        x = int(m.group(1), 16)
        if any(x - 24 <= y < x for y in offs):
            return True
    for m in re.finditer(r'&local_([0-9a-f]+)\b', body):
        x = int(m.group(1), 16)
        if any(x - 24 <= y < x for y in offs):
            return True
    return False


STACKVAR = re.compile(r'\b((?:local|[a-z]{0,3}Stack)_([0-9a-f]+))\b')


def frame_transform(c):
    """Map Ghidra's stack variables onto one array with the original frame
    layout.  local_X / xxStack_X lives at entry_sp - X in the original;
    here at frame_ + (K - X), K = frame size.  Needed when a callee fills a
    structure through a pointer to one local: the neighbouring locals must
    be where the original code expects them."""
    lines = c.split('\n')
    try:
        b = lines.index('{')
    except ValueError:
        return c
    decl = {}
    keep = []
    i = b + 1
    while i < len(lines) and lines[i].strip():
        m = re.match(r'^\s+(.+?)\s*\b((?:local|[a-z]{0,3}Stack)_([0-9a-f]+))\s*(?:\[(\d+)\])?;', lines[i])
        if m:
            decl[m.group(2)] = (m.group(1).strip(), int(m.group(3), 16), m.group(4))
        else:
            keep.append(lines[i])
        i += 1
    if not decl:
        return c
    k = max(x for t, x, n in decl.values())
    k = (k + 3) & ~3
    body = '\n'.join(lines[i:])

    def rep(m):
        nm = m.group(1)
        if nm not in decl:
            return nm
        t, x, n = decl[nm]
        addr = '((UBYTE *)frame_ + %d)' % (k - x)
        return '((%s *)%s)' % (t, addr) if n else '(*(%s *)%s)' % (t, addr)
    body = STACKVAR.sub(rep, body)
    hdr = ['    LONG frame_[%d];   /* original stack frame: %s */' % (k // 4 + 4,
           ', '.join('%s=-$%x' % (nm, x) for nm, (t, x, n) in sorted(decl.items(), key=lambda d: -d[1][1])))]
    return '\n'.join(lines[:b + 1] + hdr + keep + [''] + [body])


def fix_undefined_ext(c, body, a):
    """Ghidra prints a sign extension of an 'undefined1/2' object as a plain
    signed cast, e.g. (int)DAT_x, and a zero extension as (uint)DAT_x.
    In C the result depends on the declared type (UBYTE/UWORD here), so
    make the extension explicit: (WORD)(BYTE)x  /  (UWORD)(UBYTE)x."""
    und = {}
    gnames = {}
    gf = os.path.join(GH, 'c', '%05x.g' % a)
    if os.path.exists(gf):
        for l in open(gf):
            ga, t, n, gname = l.rstrip('\n').split('|')
            if t in ('undefined1', 'undefined', 'undefined2'):
                und[int(ga, 16)] = 1 if t != 'undefined2' else 2
                gnames[int(ga, 16)] = gname
    if not hasattr(fix_undefined_ext, 'names'):
        fix_undefined_ext.names = load_names()
    names = []
    for ad, sz in und.items():
        # the object can be called DAT_/LAB_xxxxx or have a name (names.json)
        cand = set(re.findall(r'\b(?:DAT|LAB)_%05x\b' % ad, c))
        for nm in (gnames.get(ad), fix_undefined_ext.names.get(ad)):
            if nm and not nm.startswith(('DAT_', 'LAB_', 'PTR_')) and re.search(r'\b%s\b' % re.escape(nm), c):
                cand.add(nm)
        for nm in cand:
            names.append((nm, sz))
    # locals declared undefined1/undefined2
    for m in re.finditer(r'^\s+(UBYTE|UWORD) (\w+);', c, re.M):
        if re.search(r'undefined[12]? %s;' % m.group(2), body):
            names.append((m.group(2), 1 if m.group(1) == 'UBYTE' else 2))
    for nm, sz in names:
        sg, us = ('BYTE', 'UBYTE') if sz == 1 else ('WORD', 'UWORD')
        tgt = r'(\(&%s\)\[[^\]\[]*\]|\b%s\b(?!\s*\[))' % (nm, nm)
        c = re.sub(r'\((WORD|LONG)\)\s*' + tgt, lambda m: '(%s)(%s)%s' % (m.group(1), sg, m.group(2)), c)
        c = re.sub(r'\((UWORD|ULONG)\)\s*' + tgt, lambda m: '(%s)(%s)%s' % (m.group(1), us, m.group(2)), c)
    return c


def concat_address(body):
    """CONCAT22(hi, lo) where hi/lo are assigned constants that together
    form an address inside the program (a pointer split by Ghidra into two
    words): such an address can not be relocated by the converter"""
    for m in re.finditer(r'CONCAT22\((\w+),\s*(\w+)\)', body):
        def consts(v):
            if re.match(r'^(0x[0-9a-f]+|\d+)$', v):
                return {int(v, 0)}
            return {int(x, 0) for x in re.findall(r'\b%s\s*=\s*(0x[0-9a-f]+|\d+);' % re.escape(v), body)}
        for h in consts(m.group(1)):
            for l in consts(m.group(2)):
                a = (h << 16) | (l & 0xffff)
                if 0x10000 <= a < 0x5d2e0 or 0x70000 <= a < 0x80000:
                    return True
    return False


def concat_fix(body):
    """CONCAT22(hi, lo) forming a program address from constants: replaced by
    the address as one number (turned into the object's name later, like any
    address constant). None when a part has more than one possible value
    (different addresses on different paths) or the address is not one
    the later pass recognises"""
    def consts(v):
        if re.match(r'^(0x[0-9a-f]+|\d+)$', v):
            return {int(v, 0)}
        return {int(x, 0) for x in re.findall(r'\b%s\s*=\s*(0x[0-9a-f]+|\d+);' % re.escape(v), body)}
    bad = [False]

    def rep(m):
        hs, ls = consts(m.group(1)), consts(m.group(2))
        addrs = {(h << 16) | (l & 0xffff) for h in hs for l in ls}
        prog = {a for a in addrs if 0x10000 <= a < 0x5d2e0 or 0x70000 <= a < 0x80000}
        if not prog:
            return m.group(0)
        if len(hs) != 1 or len(ls) != 1 or min(prog) % 0x100 == 0:
            bad[0] = True
            return m.group(0)
        return '0x%x' % prog.pop()
    out = re.sub(r'CONCAT22\((\w+),\s*(\w+)\)', rep, body)
    return None if bad[0] else out


VARIADIC_NAMES = set()
VARIADIC_FIXED = {}        # variadic function -> number of fixed parameters
MERGE_RX = re.compile(r'\(WORD\)\(\(ULONG\)([A-Za-z_][\w.>-]*|\(\w+\)[A-Za-z_]\w*) >> 0x10\),\s*\(WORD\)\1(?=[,)])')


def merge_variadic_longs(t):
    out = []
    i = 0
    rx = re.compile(r'\b(%s)\(' % '|'.join(map(re.escape, sorted(VARIADIC_NAMES)))) if VARIADIC_NAMES else None
    while rx:
        m = rx.search(t, i)
        if not m:
            break
        j = m.end()
        depth = 1
        while j < len(t) and depth:
            depth += {'(': 1, ')': -1}.get(t[j], 0)
            j += 1
        out.append(t[i:m.end()])
        # only the variable arguments: a fixed parameter is prototyped
        # (a WORD parameter would get only the low word of the long)
        args, _ = split_args(t[:j - 1] + ')', m.end())
        nf = VARIADIC_FIXED.get(m.group(1), 0)
        head, tail = args[:nf], args[nf:]
        out.append(','.join(head + ([MERGE_RX.sub(r'(LONG)\1', ','.join(tail))] if tail else [])) + ')')
        i = j
    out.append(t[i:])
    return ''.join(out)


def write_if_changed(path, text):
    """write only when the content changes (make then rebuilds only what
    really changed)"""
    if os.path.exists(path) and open(path).read() == text:
        return
    open(path, 'w').write(text)


def load_names():
    p = os.path.join(ROOT, 'tools/names.json')
    names = {int(k, 16): v for k, v in json.load(open(p)).items()} if os.path.exists(p) else {}
    # a game function must not have the name of an AmigaOS 1.3 function:
    # with the NDK pragmas SAS/C would compile its calls as library calls
    # (TextLength of graphics.library: found by the differential test)
    lib = open(os.path.join(ROOT, 'include/pod_lib13.h')).read()
    osn = set(re.findall(r'#pragma (?:lib|amiga)call \w+ (\w+)', lib))
    stubs = {a for a in names if 0x5ad56 <= a < 0x5b12a}      # the amiga.lib stubs themselves
    bad = sorted(v for a, v in names.items() if v in osn and a not in stubs)
    if bad:
        sys.exit('tools/names.json: names of AmigaOS functions: ' + ', '.join(bad))
    return names


def addr_name(a, names, p):
    if a in names:
        return names[a]
    if p.in_code(a):
        if a in p.funcs and a in p.insn:
            return 'FUN_%05x' % a
        return 'LAB_%05x' % a
    if a in p.alv:
        return 'ALV_%05x' % a
    return 'DAT_%05x' % a


SYMRX = re.compile(r'\b_?(?:FUN|DAT|LAB|PTR_[A-Za-z0-9_]*?|s_[A-Za-z0-9_]*?|u_[A-Za-z0-9_]*?|'
                   r'BYTE|WORD|DWORD|PTR|switchdataD|caseD)_([0-9a-fA-F]{5,8})\b')


def main():
    import disasm
    p = disasm.analyse(os.path.join(ROOT, 'orig/pod.exe'))
    names = load_names()
    # hand-written sources: functions named after they were written
    # (FUN_xxxxx -> name from tools/names.json) are renamed in place
    for f in glob.glob(os.path.join(ROOT, 'src', '*.c')) + [os.path.join(ROOT, 'c_manual.txt')]:
        if re.match(r'm[0-9a-f]{5}(_\d+)?\.c$', os.path.basename(f)) or not os.path.exists(f):
            continue
        t0 = open(f).read()
        t1 = re.sub(r'\bFUN_([0-9a-f]{5})\b', lambda m: names.get(int(m.group(1), 16), m.group(0)), t0)
        if t1 != t0:
            open(f, 'w').write(t1)
            print('renamed functions in', os.path.basename(f))
    frames = json.load(open(os.path.join(ROOT, 'build/frames.json')))
    mods = json.load(open(os.path.join(ROOT, 'build/modmap.json')))
    mod_of = {}
    for m in mods:
        for f in m['functions']:
            mod_of[int(f, 16)] = m['name']
    gtypes = {}
    for l in open(os.path.join(GH, 'globals.txt')):
        a, n, t = l.split()
        gtypes[int(a, 16)] = (int(n), t)
    a4gen = set()
    for x, ins in p.insn.items():
        if ins.op_str.replace(' ', '').endswith(',a4') and not ins.mnemonic.startswith(('cmp', 'tst')):
            a4gen.add(p.fn_of[x])
    # functions whose interior is the target of references from outside
    interior = set()
    for t, srcs in p.xrefs.items():
        f = p.fn_of.get(p.owner.get(t, -1))
        if f is None or t == f:
            continue
        for s in srcs:
            if p.fn_of.get(s) != f:
                interior.add(f)
    manual = set()
    mf = os.path.join(ROOT, 'c_manual.txt')
    if os.path.exists(mf):
        for l in open(mf):
            l = l.split('#')[0].strip()
            if l:
                manual.add(int(l.split()[0], 16))
    # hand-written sources (no 'Generated by' mark): every function header
    # comment "Name   [$xxxxx]" marks a hand-written function
    hand_files = [f for f in glob.glob(os.path.join(ROOT, 'src', '*.c'))
                  if 'Generated by tools/ghidra2c.py' not in open(f).read(400)]
    for f in hand_files:
        for x in re.findall(r'^ \* \w+\s+\[\$([0-9a-fA-F]{5})\]', open(f).read(), re.M):
            manual.add(int(x, 16))
    variadic = set()
    for l in open(os.path.join(ROOT, 'build/ghidra_apply.txt')):
        if l.startswith('FUNC ') and l.rstrip().endswith('...'):
            variadic.add(int(l.split()[1], 16))
    for l in open(os.path.join(ROOT, 'build/ghidra_apply.txt')):
        if l.startswith('FUNC ') and l.rstrip().endswith('...'):
            f = l.split()
            VARIADIC_FIXED[addr_name(int(f[1], 16), names, p)] = len(f) - 5
    for v in variadic:
        VARIADIC_NAMES.add(addr_name(v, names, p))
    skip_manual = set()
    sm = os.path.join(ROOT, 'c_skip.txt')
    if os.path.exists(sm):
        for l in open(sm):
            l = l.split('#')[0].strip()
            if l:
                skip_manual.add(int(l, 16))

    protos = {}
    bodies = {}
    why = collections.Counter()
    for fn in sorted(glob.glob(os.path.join(GH, 'c', '*.c'))):
        a = int(os.path.basename(fn)[:-2], 16)
        if not p.in_code(a) or a not in p.funcs:
            continue
        txt = open(fn).read()
        txt = re.sub(r'/\* WARNING: (Unknown calling convention|Removing unreachable block[^*]*|'
                     r'Globals starting with[^*]*|Variable defined which should be unmapped[^*]*)\s*\*/\n*', '', txt)
        sig_end = txt.find('\n{')
        sig = ' '.join(txt[:sig_end].split())
        sig = re.sub(r'/\*.*?\*/', '', sig).strip()
        protos[a] = sig
        # "f(...);  return extraout_D0w;": the function returns what the
        # call left in D0
        txt = re.sub(r'(?m)^(\s*)(\w+\([^;\n]*\));\n\s*return (extraout_D0(?:w|b|u)?);',
                     lambda m: '%sreturn (%s)%s;' % (m.group(1), {'extraout_D0w': 'short', 'extraout_D0b': 'char',
                                                                'extraout_D0u': 'short'}.get(m.group(3), 'long'),
                                                     m.group(2)), txt)
        txt = re.sub(r'(?m)^\s+\w+ extraout_D0\w*;\n(?![\s\S]*\bextraout_D0)', '', txt)
        body = txt
        reason = None
        if a in manual:
            reason = 'hand-written (c_manual.txt)'
        elif concat_address(body) and concat_fix(body) is None:
            reason = 'program address split into two words (CONCAT22)'
        elif a in a4gen:
            reason = 'a4 general'
        elif a in interior:
            reason = 'interior entry'
        elif a in skip_manual:
            reason = 'manual skip'
        elif a >= 0x5a000:
            reason = 'runtime library'
        elif not frames.get(hex(a), {}).get('ok', False):
            reason = 'frame analysis'
        else:
            for rx in REJECT:
                if rx == '<':
                    continue
                if re.search(rx, body):
                    reason = rx
                    break
        if reason:
            why[reason] += 1
            continue
        if concat_address(body):
            body = concat_fix(body)
        bodies[a] = body
    print('convertible', len(bodies), 'rejected', sum(why.values()))
    for k, v in why.most_common():
        print('   %5d %s' % (v, k))

    used_globals = collections.defaultdict(set)
    addrconst = {}

    # functions renamed in tools/names.json after the Ghidra pass: Ghidra
    # still prints the old name, translate it by address
    renamed = {}
    for l in open(os.path.join(GH, 'functions.txt')):
        f = l.split()
        # (code only: Ghidra gives the ALV thunks in the DATA hunk the name
        # of their target too)
        if len(f) >= 2 and not f[1].startswith('FUN_') and p.in_code(int(f[0], 16)):
            cur = addr_name(int(f[0], 16), names, p)
            if cur != f[1]:
                renamed[f[1]] = cur

    gvf = [x for x in json.load(open(os.path.join(ROOT, 'tools/structs.json')))['structs']
           if x['name'] == 'GameVars'][0]['fields']

    def gv_field(off):
        for o, ty, n, nm, _ in gvf:
            sz = {'BYTE': 1, 'UBYTE': 1, 'WORD': 2, 'UWORD': 2}.get(ty, 4)
            if o <= off < o + sz * n:
                if n == 1 and off == o:
                    return nm
                if (off - o) % sz == 0 and n > 1:
                    return '%s[%d]' % (nm, (off - o) // sz)
        return 'unk_%03x' % off

    gnames = {v for k, v in names.items() if p.in_data(k)}
    # access sizes of the custom registers, per function (absolute operands)
    custom_sizes = collections.defaultdict(set)
    for ia, ins in p.insn.items():
        if '$dff' in ins.op_str and ins.mnemonic[-2:] in ('.b', '.w', '.l'):
            for r in re.findall(r'\$(dff[0-9a-f]{3})\.l', ins.op_str):
                custom_sizes[(p.fn_of.get(ia), int(r, 16))].add({'b': 1, 'w': 2, 'l': 4}[ins.mnemonic[-1]])
    # variadic functions -> number of fixed parameters
    varnames = {}
    for f, s in protos.items():
        if '...' in s:
            ps = s[s.index('(') + 1:s.rindex(')')].split(',')
            varnames[addr_name(f, names, p)] = len([x for x in ps if x.strip() and x.strip() != '...'])
    # size of the scalar globals (globals.txt), by C name
    gsize_by_name = {addr_name(g, names, p): n for g, (n, ty) in gtypes.items()
                     if n in (2, 4) and '[' not in ty}

    def conv(text, a):
        t = text
        # GameVars fields named after the last Ghidra run: unk_XXX -> name
        t = re.sub(r'(GameVars->)unk_([0-9a-f]{3})\b', lambda m: m.group(1) + gv_field(int(m.group(2), 16)), t)
        if renamed:
            t = re.sub(r'\b(%s)\b' % '|'.join(map(re.escape, renamed)), lambda m: renamed[m.group(1)], t)
        # custom chip registers ($DFFxxx): Ghidra does not give the access
        # size reliably (a byte btst on DMACONR shows as the word register),
        # so the size comes from the instructions of the function that
        # address the register absolutely; with no such instruction, or
        # with several sizes, the name stays and the function stays in
        # assembler (SAS/C rejects it). &DAT_dffxxx is just the address.
        t = re.sub(r'&_?DAT_00(dff[0-9a-f]{3})\b', r'((volatile UBYTE *)0x\1)', t)
        def custom(m):
            reg = int(m.group(1), 16)
            sz = custom_sizes.get((a, reg), set())
            if len(sz) != 1:
                return m.group(0)
            ty = {1: 'UBYTE', 2: 'UWORD', 4: 'ULONG'}[sz.pop() if False else next(iter(sz))]
            return '(*(volatile %s *)0x%x)' % (ty, reg)
        t = re.sub(r'\b_?DAT_00(dff[0-9a-f]{3})\b', custom, t)
        # constants Ghidra took for addresses outside the program: numbers
        def notaddr(m):
            v = int(m.group(2), 16)
            if p.in_code(v) or p.in_data(v):
                return m.group(0)
            return '%s0x%x' % (m.group(1) or '', v)
        t = re.sub(r'(\(\w+ ?\**\))?&(?:DAT|UNK)_0*([0-9a-f]{5,8})\b', notaddr, t)
        # xRam000NNNNN: a global Ghidra did not type; read it with the size
        # it has in the original data
        def ramref(m):
            v = int(m.group(2), 16)
            if not (p.in_code(v) or p.in_data(v)):
                return m.group(0)
            n = gtypes.get(v, (1, ''))[0]
            sgn = m.group(1) in 'clis'
            ty = {1: 'BYTE', 2: 'WORD', 4: 'LONG'}.get(n, 'LONG')
            used_globals[a].add(v); addrconst.setdefault(a, set()).add(v)
            return '(*(%s%s *)&%s)' % ('' if sgn else 'U', ty, addr_name(v, names, p))
        t = re.sub(r'\b([a-z])Ram0*([0-9a-f]{5})\b', ramref, t)
        # calls through a global that holds a code address
        def gcall(m):
            nm = m.group(1)
            if nm.startswith('DAT_') or nm in gnames:
                return '(*(LONG (*)())%s)(' % nm
            return m.group(0)
        t = re.sub(r'\(\*(\w+)\)\(', gcall, t)
        if a != -1:                   # not in the prototypes
            t = arith_ops(t)
        # comparisons with a null pointer: plain 0 works whatever the
        # declared type of the other side
        t = re.sub(r'([!=]=) \(\w+ \*+\)0x0\b', r'\1 0', t)
        # GameVars is both a type and the global pointer: casts use the tag
        t = re.sub(r'\(GameVars \*\)', '(struct GameVars *)', t)
        # OS library bases are typed pointers: offsets are byte offsets
        t = re.sub(r'\b(SysBase|DOSBase|GfxBase|IntuitionBase) \+ ', r'(UBYTE *)\1 + ', t)
        for rx, rep in TYPEMAP:
            t = re.sub(rx, rep, t)

        def symrep(m):
            ad = int(m.group(1), 16)
            full = m.group(0)
            if full.startswith(('caseD', 'switchdataD')):
                return full
            nm = addr_name(ad, names, p)
            if not nm.startswith('FUN_') and nm not in names.values() or nm.startswith(('DAT_', 'LAB_', 'ALV_')):
                used_globals[a].add(ad)
            elif ad in names and ad not in p.funcs:
                used_globals[a].add(ad)
            return nm
        # thunk calls (*_FUN_x)( -> FUN_x(
        t = re.sub(r'\(\*_(FUN_[0-9a-f]+)\)\(', r'\1(', t)
        t = SYMRX.sub(symrep, t)
        # variadic calls: Ghidra splits a long argument into two words
        # "(WORD)((ULONG)x >> 0x10),(WORD)x"; the pushed bytes are the same
        # as one long, so write it as one -- only inside calls to variadic
        # functions (elsewhere the two words are two real parameters)
        t = merge_variadic_longs(t)

        # numeric constants that are really addresses of code/data objects
        def numrep(m):
            v = int(m.group(1), 16)
            if v % 0x100 == 0:
                return m.group(0)
            def code_string(x):
                # NUL-terminated text inside a data area of the code hunk
                o = p.owner.get(x)
                if o is not None and o in p.insn:
                    return False
                k = 0
                while p.in_code(x + k) and 32 <= p.b(x + k, 1)[0] < 127 and k < 200:
                    k += 1
                return k >= 1 and p.b(x + k, 1) == b'\0'
            if p.in_code(v) and (v in p.labels or v in p.funcs or code_string(v)):
                if v in p.funcs and v in p.insn:
                    return '(LONG)%s' % addr_name(v, names, p)
                used_globals[a].add(v); addrconst.setdefault(a, set()).add(v)
                return '(LONG)%s' % addr_name(v, names, p)
            if p.in_data(v):
                # any constant inside the DATA hunk is an address: the DATA
                # hunk moves in the rebuilt program (C literals come first)
                used_globals[a].add(v); addrconst.setdefault(a, set()).add(v)
                return '(LONG)&%s' % addr_name(v, names, p)
            return m.group(0)
        t = re.sub(r'(?<![\w.])0x([0-9a-f]{5})\b(?![\w(])', numrep, t)
        # goto labels inside the function keep a distinct prefix
        t = re.sub(r'\bLAB_([0-9a-f]{5})\b(?=:|;)', lambda m: 'L_' + m.group(1)
                   if int(m.group(1), 16) in p.owner and p.fn_of.get(p.owner[int(m.group(1), 16)]) == a
                   else m.group(0), t)
        t = re.sub(r'goto LAB_([0-9a-f]{5});', lambda m: 'goto L_%s;' % m.group(1), t)
        if a != -1:
            def is_addr(v):
                if p.in_code(v) and (v in p.labels or v in p.funcs):
                    used_globals[a].add(v); addrconst.setdefault(a, set()).add(v)
                    return ('' if p.in_code(v) else '&') + addr_name(v, names, p)
                return None
            t = join_split_pointers(t, varnames, is_addr)
        # (byte)X / (short)X of a wider global: Ghidra means its low part
        # (SUBPIECE), i.e. the last bytes in big-endian order; the extern of
        # the file may declare X with the size of this access, so the part
        # is addressed explicitly (correct whatever the declaration)
        def lowpart(m):
            ty, nm = m.group(1), m.group(2)
            n = gsize_by_name.get(nm, 0)
            k = {'UBYTE': 1, 'BYTE': 1, 'UWORD': 2, 'WORD': 2}[ty]
            if n not in (2, 4) or k >= n or a == -1:
                return m.group(0)
            return '(*(%s *)((UBYTE *)&%s + %d))' % (ty, nm, n - k)
        t = re.sub(r'\((UBYTE|BYTE|UWORD|WORD)\)(\w+)\b(?!\s*[\[(.]|->)', lowpart, t)
        return t

    # prototypes: one header per original module, include/<name>.h, named
    # like its C file (tools/file_names.json); pod_protos.h includes them all
    fnames = json.load(open(os.path.join(ROOT, 'tools/file_names.json')))
    modinfo = {m['name']: m for m in mods}
    mh = open(os.path.join(ROOT, 'include/pod_manual.h')).read()
    manual_protos = set(re.findall(r'\b(\w+)\s*\(', mh))
    # hand-written module headers declare their functions themselves
    for f in glob.glob(os.path.join(ROOT, 'include', '*.h')):
        ht = open(f).read()
        if '(generated by tools/ghidra2c.py' not in ht[:300] and not os.path.basename(f).startswith('pod'):
            manual_protos |= set(re.findall(r'^\w[\w\s\*]*?\b(\w+)\s*\(', ht, re.M))
    # library functions declared (with #pragma libcall) in pod_lib13.h
    manual_protos |= set(re.findall(r'^\w[\w ]*?\**(\w+)\(', open(os.path.join(ROOT, 'include/pod_lib13.h')).read(), re.M))
    # C library / amiga.lib functions declared in pod_libc.h
    manual_protos |= set(re.findall(r'\b(\w+)\(', open(os.path.join(ROOT, 'include/pod_libc.h')).read()))
    modprotos = collections.OrderedDict()
    for a, sig in sorted(protos.items()):
        if addr_name(a, names, p) in manual_protos:
            continue                  # readable prototype in pod_manual.h
        if addr_name(a, names, p) in ARITH:
            continue                  # register arguments: calls become operators
        s = conv(sig, -1)
        if not s.strip() or '(' not in s:
            continue
        modprotos.setdefault(mod_of.get(a, ''), []).append(s + ';')
    old_headers = {f for f in glob.glob(os.path.join(ROOT, 'include', '*.h'))
                   if '(generated by tools/ghidra2c.py, module header)' in open(f).read(300)}
    new_headers = set()
    P = ['/* pod_protos.h - prototypes of all game functions (generated by tools/ghidra2c.py)',
         ' * One header per module of the original program, named like the C',
         ' * file of the module (src/<name>.c); the original module (start',
         ' * address) is in the first line of each header.',
         ' * Types follow the original Lattice -w ABI: WORD/BYTE arguments are',
         ' * pushed as 16-bit words, LONG and pointers as 32-bit longs. */',
         '#ifndef POD_PROTOS_H', '#define POD_PROTOS_H', '']
    for mname, ps in modprotos.items():
        if not mname:
            P += ps
            continue
        fn = fnames.get(mname, mname)
        mi = modinfo[mname]
        guard = 'POD_%s_H' % fn.upper()
        P.append('#include "%s.h"' % fn)
        hp = os.path.join(ROOT, 'include', fn + '.h')
        if os.path.exists(hp) and hp not in old_headers:
            continue                  # hand-written header: the module's interface
        new_headers.add(hp)
        write_if_changed(hp, '\n'.join(
            ['/* %s.h - functions of original module %s ($%05x-$%05x)' % (
                fn, mname, int(mi['start'], 16), int(mi['end'], 16)),
             ' * (generated by tools/ghidra2c.py, module header) */',
             '#ifndef ' + guard, '#define ' + guard, ''] + ps + ['', '#endif', '']))
    for mname in sorted(fnames):
        fn = fnames[mname]
        inc = '#include "%s.h"' % fn
        if inc not in P and os.path.exists(os.path.join(ROOT, 'include', fn + '.h')):
            P.append(inc)
    P += ['', '#endif', '']
    for f in old_headers - new_headers:
        os.remove(f)
    write_if_changed(os.path.join(ROOT, 'include/pod_protos.h'), '\n'.join(P))

    def ctype(t, nm):
        """Ghidra data type display name -> C declaration of nm"""
        arr = ''
        m2 = re.match(r'(.*?)\s*\[(\d+)\]$', t)
        if m2:
            t, arr = m2.group(1), '[%s]' % m2.group(2)
        for rx, rep in TYPEMAP:
            t = re.sub(rx, rep, t)
        t = re.sub(r'\b(pointer|addr|pointer32)\b', 'void *', t).strip()
        if t.startswith('void *') and t.count('*') > 1:
            t = 'void *'
        if re.search(r'string|CString', t) and '*' not in t:
            return 'BYTE %s[]' % nm
        m3 = re.match(r'^(const )?([A-Za-z_][A-Za-z0-9_]*)((?: ?\*)*)$', t)
        if not m3:
            t = 'UBYTE'
        elif m3.group(2) not in ('UBYTE', 'UWORD', 'ULONG', 'BYTE', 'WORD', 'LONG', 'void', 'CODE') + STRUCTS:
            t = 'UBYTE' + m3.group(3)       # unknown Ghidra type: keep pointer level
        if t.startswith('CODE') and '*' not in t:
            t = 'UBYTE'
        return '%s %s%s' % (t, nm, arr)

    clabels = set()

    def externs_of(c, a):
        """{name: declaration} of the DATA objects used by function a"""
        gf = os.path.join(GH, 'c', '%05x.g' % a)
        res = {}
        if not os.path.exists(gf):
            return res
        done = set()
        for l in open(gf):
            ga, t, n, gname = l.rstrip('\n').split('|')
            ga = int(ga, 16)
            nm = addr_name(ga, names, p)
            # functions (also once named in tools/names.json) are declared by pod_protos.h
            if nm in ('SysBase', 'DOSBase', 'GfxBase', 'IntuitionBase'):
                # declared by pod_lib13.h, defined by asm/data*.asm: the data
                # module must export it, or slink takes the auto-open one of
                # scs.lib (and the library start-up code with it)
                if re.search(r'\b%s\b' % nm, c):
                    clabels.add(ga)
                continue
            if nm.startswith('FUN_') or ga in p.funcs or ga in p.alv:
                continue
            if ga >= 0x200000 or not (p.in_code(ga) or p.in_data(ga)):
                continue
            if nm in done or not re.search(r'\b%s\b' % nm, c):
                continue
            done.add(nm)
            clabels.add(ga)
            # objects inside the CODE hunk (string constants) are not in the
            # near data section: address them absolutely
            if p.in_code(ga):
                res[nm] = 'extern __far %s;' % ctype(t, nm)
            else:
                # volatile: every access goes to memory as in the original
                # (variables changed by interrupt code, busy-wait loops)
                d = ctype(t, nm)
                if '*' in d.split(nm)[0]:
                    d = d.replace('*' + ' ' + nm, '* volatile ' + nm) if ('* ' + nm) in d else d.replace(nm, 'volatile ' + nm, 1)
                else:
                    d = 'volatile ' + d
                res[nm] = 'extern %s;' % d
        for ga in addrconst.get(a, ()):
            nm = addr_name(ga, names, p)
            if ga in p.funcs:
                continue
            if nm not in res:
                clabels.add(ga)
                res[nm] = ('extern __far BYTE %s[];' if p.in_code(ga) else 'extern UBYTE %s;') % nm
        return res

    out = collections.defaultdict(list)
    file_ext = {}
    cf = []
    for a, body in sorted(bodies.items()):
        c = conv(body, a)
        c = fix_undefined_ext(c, body, a)
        # Ghidra's partial access x._O_S_: S bytes at byte offset O of x in
        # memory (big-endian: p1._1_1_ is the low byte of a word p1)
        c = re.sub(r'\b(\w+)\._(\d+)_(\d+)_\b',
                   lambda m: '(*(%s *)((UBYTE *)&%s + %s))' % ({'1': 'UBYTE', '2': 'UWORD', '4': 'ULONG'}[m.group(3)],
                                                             m.group(1), m.group(2)) if m.group(3) in '124' else m.group(0), c)
        # constant indexes of known arrays by their names
        c = re.sub(r'->ability\[(\d)\]', lambda m: '->ability[%s]' % ('AB_STR', 'AB_INT', 'AB_WIS', 'AB_DEX', 'AB_CON', 'AB_CHA')[int(m.group(1))], c)
        if split_struct(body):
            c = frame_transform(c)
        # local arrays: Ghidra sizes them from the accesses it sees; string
        # buffers can be longer in practice and the SAS/C frame layout is
        # different from Lattice's, so give every local array headroom
        c = re.sub(r'^(\s+(?:UBYTE|BYTE|UWORD|WORD|ULONG|LONG) \w+ )\[(\d+)\];',
                   lambda m: '%s[%d];   /* Ghidra: %s */' % (m.group(1), int(m.group(2)) + 64, m.group(2)),
                   c, flags=re.M)
        # struct variables on the stack: Ghidra types a stack buffer after
        # the struct pointer it is passed as, but the buffer can be longer
        # (e.g. $60 bytes cleared in an Item of $46): give them the same
        # headroom as the arrays, inside a union
        def struct_local(m):
            return '%sunion { %s v; UBYTE pad[sizeof(%s) + 64]; } %s;   /* Ghidra: %s */' % (
                m.group(1), m.group(2), m.group(2), m.group(3), m.group(2))
        sl = re.findall(r'^\s+(?:%s) (\w+);' % '|'.join(STRUCTS), c, flags=re.M)
        c = re.sub(r'^(\s+)(%s) (\w+);' % '|'.join(STRUCTS), struct_local, c, flags=re.M)
        for v in sl:
            c = re.sub(r'\b%s\b(?! *;   /\* Ghidra)' % v, v + '.v', c)
        c = tidy(c)
        c = string_comments(c, p.b)
        c = effect_constants(c, EFNAMES)
        # GameMode values by name
        c = re.sub(r'\bGameMode(\s*(?:==|!=|=)\s*)(\d+|0x[0-9a-f]+)\b(?!\s*[*/+-])',
                   lambda m: 'GameMode%s%s' % (m.group(1), GMNAMES.get(int(m.group(2), 0), m.group(2))), c)
        ex = externs_of(c, a)
        m = mod_of.get(a, 'misc')
        # functions of one file must agree on the type of every global:
        # otherwise the function goes to the next file of the module
        k = 0
        while True:
            mk = m if k == 0 else '%s_%d' % (m, k)
            fx = file_ext.setdefault(mk, {})
            if all(fx.get(n, d) == d for n, d in ex.items()):
                fx.update(ex)
                m = mk
                break
            k += 1
        fr = frames.get(hex(a), {})
        callers = sorted({addr_name(p.fn_of.get(x, x), names, p) for x in p.xrefs.get(a, ()) if p.fn_of.get(x)})
        hdr = ['/*', ' * %s   [$%05x, original module %s]' % (addr_name(a, names, p), a, m)]
        if callers:
            hdr.append(' * called from: ' + ', '.join(callers[:8]) + (' ...' if len(callers) > 8 else ''))
        hdr.append(' */')
        out[m].append('\n'.join(hdr) + '\n' + c.strip() + '\n')
        cf.append(a)
    # globals
    allg = set()
    for s in used_globals.values():
        allg |= s
    G = ['/* pod_globals.h - DATA hunk objects used by the C code (generated).',
         ' * They are defined, in their original order, by asm/data*.asm. */',
         '#ifndef POD_GLOBALS_H', '#define POD_GLOBALS_H', '']
    for g in sorted(allg):
        nm = addr_name(g, names, p)
        if nm in ('SysBase', 'DOSBase', 'GfxBase', 'IntuitionBase'):
            continue
        n, t = gtypes.get(g, (1, 'undefined1'))
        t = t.replace('_', ' ')
        ct = t
        for rx, rep in TYPEMAP:
            ct = re.sub(rx, rep, ct)
        arr = ''
        m2 = re.match(r'(.*)\[(\d+)\]$', ct)
        if m2:
            ct, arr = m2.group(1), '[%s]' % m2.group(2)
        if 'string' in ct or 'TerminatedCString' in ct or ct.startswith('ds'):
            ct, arr = 'BYTE', '[]'
        if not re.match(r'^[A-Za-z_][A-Za-z0-9_ ]*\**$', ct.strip()):
            ct = {1: 'UBYTE', 2: 'UWORD', 4: 'ULONG'}.get(n, 'UBYTE')
            arr = '' if n in (1, 2, 4) else '[]'
        if ct.strip() in ('pointer', 'addr'):
            ct = 'void *'
        if 'CODE' in ct and '*' in ct:
            ct = 'CODE *'
        G.append('extern %s %s%s;' % (ct.strip(), nm, arr))
    G += ['', '#endif', '']
    write_if_changed(os.path.join(ROOT, 'include/pod_globals.h'), '\n'.join(G))
    os.makedirs(os.path.join(ROOT, 'src'), exist_ok=True)
    old_gen = {f for f in glob.glob(os.path.join(ROOT, 'src', '*.c'))
               if 'Generated by tools/ghidra2c.py' in open(f).read(300)}     # generated files only
    new_gen = set()
    declared = set(manual_protos)
    for ps in modprotos.values():
        declared |= {re.search(r'(\w+)\(', s).group(1) for s in ps if re.search(r'(\w+)\(', s)}
    fnnames = {addr_name(f, names, p) for f in p.funcs}
    for m, fs in out.items():
        body = '\n'.join(fs)
        miss = sorted({x for x in re.findall(r'\b([A-Z]\w+)\b(?!\s*\()', body)
                       if x in fnnames and x not in declared})
        if miss:
            file_ext.setdefault(m, {}).update({x: 'extern LONG %s();   /* no prototype: used as a value */' % x
                                               for x in miss})
    for m, fs in out.items():
        base, _, k = m.partition('_')
        fn = fnames.get(base, base) + ('_' + k if k else '')
        mi = modinfo.get(base)
        rng = ' ($%05x-$%05x)' % (int(mi['start'], 16), int(mi['end'], 16)) if mi else ''
        ph = ('include/%s.h' % fnames.get(base, base)) if mi else 'include/pod_protos.h'
        funcs = re.findall(r'^ \* (\w+)   \[\$', '\n'.join(fs), re.M)
        if os.path.exists(os.path.join(ROOT, 'src', fn + '.c')) and \
                os.path.join(ROOT, 'src', fn + '.c') not in old_gen:
            fn += '_gen'              # a hand-written file has this name
        new_gen.add(os.path.join(ROOT, 'src', fn + '.c'))
        write_if_changed(os.path.join(ROOT, 'src', fn + '.c'),
            '/* %s.c - functions of original module %s%s, reconstructed in C.\n'
            ' * Generated by tools/ghidra2c.py from the Ghidra decompilation;\n'
            ' * compile with SAS/C 6.58 (see Makefile).\n'
            ' * Functions: %s\n'
            ' * Prototypes: %s%s */\n\n#include "pod.h"\n\n' % (
                fn, base, rng, textwrap.fill(', '.join(funcs), 70,
                                            subsequent_indent=' *   ').lstrip(), ph,
                (';\n * the other functions of the module: asm/%s.asm' % base) if mi else '')
            + '/* DATA hunk objects used here (defined in asm/data*.asm) */\n'
            + ''.join(d + '\n' for n, d in sorted(file_ext.get(m, {}).items())) + '\n'
            + '\n'.join(fs))
    for f in old_gen - new_gen:
        os.remove(f)
    # objects used by the hand-written sources need a label too
    dnames = {v: k for k, v in names.items() if p.in_data(k) or p.in_code(k) and k not in p.funcs}
    for f in hand_files:
        for w in set(re.findall(r'\b[A-Za-z_]\w*\b', open(f).read())):
            if w in dnames:
                clabels.add(dnames[w])
    write_if_changed(os.path.join(ROOT, 'build/c_labels.txt'), ''.join('0x%x\n' % x for x in sorted(clabels)))
    open(os.path.join(ROOT, 'c_funcs.txt'), 'w').write(
        '# functions taken from src/ instead of asm/ (generated by tools/ghidra2c.py)\n' +
        ''.join('0x%x %s\n' % (a, addr_name(a, names, p)) for a in sorted(cf + sorted(manual))))
    print('modules', len(out), 'functions', len(cf), 'globals', len(allg))


if __name__ == '__main__':
    main()

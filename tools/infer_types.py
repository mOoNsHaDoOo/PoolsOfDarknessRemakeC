#!/usr/bin/env python3
"""Propagate struct pointer types to function parameters.

Reads the Ghidra decompilation (build/ghidra_full/c): for every call
FUN_x(a1, a2, ...) where argument i is an expression of a struct pointer
type in the caller (typed global, typed parameter or local), vote that
parameter i of FUN_x has that type.  A parameter gets the type when all
votes agree.  Output build/ptypes.json, used by tools/gen_structs.py.
Run Ghidra again afterwards: new typed parameters give new votes."""
import os, re, glob, json, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = json.load(open(os.path.join(ROOT, 'tools/structs.json')))
SN = [s['name'] for s in spec['structs']]
names = json.load(open(os.path.join(ROOT, 'tools/names.json')))
fnaddr = {}
for a, n in names.items():
    fnaddr[n] = int(a, 16)
# variadic functions (printf family): their arguments have any type
VARIADIC = set()
for l in open(os.path.join(ROOT, 'build/ghidra_apply.txt')):
    if l.startswith('FUNC ') and l.rstrip().endswith('...'):
        VARIADIC.add(int(l.split()[1], 16))
# arguments that are certainly not struct pointers vote against
AGAINST = re.compile(r'^(".*"|&?[a-z]{1,2}Stack_\w+|0x[0-9a-f]*[1-9a-f][0-9a-f]*|[1-9]\d*|&DAT_\w+|&LAB_\w+|&s_\w+)$')
# generic memory/string/file functions: any pointer goes there
GENERIC = {'MoveMem', 'SetMem', 'ClearMem', 'strcpy', 'strlen', 'StrLength', 'FormatTo',
           'FormatText', 'FileRead', 'PrintAt', 'PrintTextBox', 'PoolAlloc', 'PoolFree',
           'HuffmanDecode', 'UnpackLZ', 'UnpackLZBlock', 'UnpackBits', 'GlibEntryAddr', 'GlibEntrySize',
           'ImageHeader', 'GlibUnpackEntry', 'ResourceShift', 'ReverseBytes'}
for nm in GENERIC:
    if nm in fnaddr:
        VARIADIC.add(fnaddr[nm])
votes = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
tyrx = re.compile(r'\b(%s)\s*\*\s*(\w+)\s*[;,)]' % '|'.join(SN))
# pointer-to-struct fields: (struct, field) -> 'Type*'
FIELDS = {}
for st in spec['structs']:
    for off, t, cnt, fname, doc in st['fields']:
        if t.endswith('*') and t.rstrip(' *') in SN:
            FIELDS[(st['name'], fname)] = t.replace(' ', '')
glob_types = {}
for a, t in spec.get('globals', {}).items():
    if t.endswith('*'):
        nm = names.get(a)
        for x in filter(None, [nm, 'PTR_%08x' % int(a, 16), 'DAT_%08x' % int(a, 16)]):
            glob_types[x] = t.replace(' ', '')


def split_args(s):
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch == ',' and depth == 0:
            out.append(cur); cur = ''
            continue
        depth += {'(': 1, ')': -1}.get(ch, 0)
        cur += ch
    out.append(cur)
    return [x.strip() for x in out]


for f in glob.glob(os.path.join(ROOT, 'build/ghidra_full/c/[1-5]*.c')):
    t = open(f).read()
    typed = dict(glob_types)
    for m in tyrx.finditer(t):
        typed[m.group(2)] = m.group(1) + '*'
    for m in re.finditer(r'\b(FUN_([0-9a-f]+)|([A-Z]\w+))\(', t):
        callee = int(m.group(2), 16) if m.group(2) else fnaddr.get(m.group(3))
        if callee is None or callee in VARIADIC:
            continue
        j = m.end(); depth = 1
        while j < len(t) and depth:
            depth += {'(': 1, ')': -1}.get(t[j], 0); j += 1
        for i, arg in enumerate(split_args(t[m.end():j - 1])):
            a = re.sub(r'^\((?:undefined\d?|long|ulong|int|uint|char|byte)\s*\**\)\s*', '', arg).strip()
            # a struct field of a known type, behind any cast: x->readied[0] is an Item *
            fm = re.match(r'^(?:\(\w+ \*\))?(\w+)->(\w+)(?:\[[^\]]*\])?$', a)
            if fm and fm.group(1) in typed:
                ft = FIELDS.get((typed[fm.group(1)].rstrip('*'), fm.group(2)))
                if ft:
                    votes[callee][i][ft] += 1
                    continue
            if a in typed:
                votes[callee][i][typed[a]] += 1
            elif AGAINST.match(a):
                votes[callee][i]['against'] += 1
# backward: a parameter of the function itself that Ghidra casts to one
# struct pointer type only (because it is passed to a typed parameter) and
# never to another struct pointer type gets that type
own = collections.defaultdict(dict)
for f in glob.glob(os.path.join(ROOT, 'build/ghidra_full/c/[1-5]*.c')):
    t = open(f).read()
    a = int(os.path.basename(f)[:-2], 16)
    hdr = re.search(r'^\w[\w *]*?\b\w+\(([^)]*)\)\s*\n\{', t, re.M)
    if not hdr or a in VARIADIC:
        continue
    for i, decl in enumerate(x.strip() for x in hdr.group(1).split(',')):
        m = re.match(r'^(?:undefined \*|long|ulong|undefined4) ?(p\d+)$', decl)
        if not m:
            continue
        casts = set(re.findall(r'\((%s) \*\)%s\b' % ('|'.join(SN), m.group(1)), t))
        if len(casts) == 1:
            own[a][i] = casts.pop() + '*'
out = {}
for a, ps in own.items():
    for i, ty in ps.items():
        c = votes.get(a, {}).get(i)
        if not (c and (c.get('against') or any(k != ty for k in c if c[k]))):
            out.setdefault(hex(a), {})[str(i)] = ty
for callee, ps in votes.items():
    for i, c in ps.items():
        if c.get('against'):
            continue
        c = {k: v for k, v in c.items() if v}
        if len(c) == 1:
            out.setdefault(hex(callee), {})[str(i)] = list(c)[0]
p = os.path.join(ROOT, 'build/ptypes.json')
# parameters typed by the previous pass: their callers now pass typed
# expressions, so they keep voting; keep those not contradicted
if os.path.exists(p):
    for k, v in json.load(open(p)).items():
        for i, ty in v.items():
            c = votes.get(int(k, 16), {}).get(int(i))
            if int(k, 16) not in VARIADIC and not (c and (c.get('against') or len([x for x in c if c[x]]) > 1)):
                out.setdefault(k, {}).setdefault(i, ty)
json.dump(out, open(p, 'w'), indent=0)
print('typed parameters', sum(len(v) for v in out.values()))

#!/usr/bin/env python3
"""Turn unk_XXX bytes into typed members from the access statistics of the
Ghidra decompilation (see field_usage.py): an even offset read as a long or
pointer becomes a 4-byte member, as a word a 2-byte member.  Members get a
neutral name by type and offset (l_XXX, w_XXX, p_XXX) until a real name is
known; named members in structs.json are never touched.
usage: promote_fields.py Struct [min_uses]"""
import os, re, glob, json, sys, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sp = os.path.join(ROOT, 'tools/structs.json')
spec = json.load(open(sp))
SN = [s['name'] for s in spec['structs']]
names = json.load(open(os.path.join(ROOT, 'tools/names.json')))
want = sys.argv[1]
minu = int(sys.argv[2]) if len(sys.argv) > 2 else 2
gtypes = {names.get(a, ''): t.replace(' ', '').rstrip('*').split('[')[0] for a, t in spec['globals'].items()}
use = collections.defaultdict(collections.Counter)
tyrx = re.compile(r'\b(%s)\s*\*\s*(\w+)\s*[;,)]' % '|'.join(SN))
for f in glob.glob(os.path.join(ROOT, 'build/ghidra_full/c/[1-5]*.c')):
    t = open(f).read()
    vt = dict(gtypes)
    for m in tyrx.finditer(t):
        vt[m.group(2)] = m.group(1)
    for m in re.finditer(r'(\*\((\w+ ?\**) ?\*\)\s*&)?\b(\w+)->unk_([0-9a-f]{3})\b', t):
        if vt.get(m.group(3)) != want or not m.group(2):
            continue
        k = m.group(2).replace(' ', '')
        size = 4 if (k.endswith('*') or k in ('long', 'ulong', 'undefined4')) else \
            2 if k in ('int', 'uint', 'short', 'ushort', 'undefined2') else 0
        if size:
            ty = k.rstrip('*') + '*' if k.endswith('*') and k.rstrip('*') in SN else None
            use[int(m.group(4), 16)][(size, ty)] += 1
    # byte-wise assembly of a long: x._1_1_ = p->unk_00d ...
    for m in re.finditer(r'_0_1_ = (\w+)->unk_([0-9a-f]{3})', t):
        if vt.get(m.group(1)) == want:
            o = int(m.group(2), 16)
            if re.search(r'_3_1_ = %s->unk_%03x' % (m.group(1), o + 3), t):
                use[o][(4, None)] += 1
            elif re.search(r'_1_1_ = %s->unk_%03x' % (m.group(1), o + 1), t):
                use[o][(2, None)] += 1
st = next(s for s in spec['structs'] if s['name'] == want)
taken = set()
for off, t, cnt, nm, doc in st['fields']:
    sz = 4 if t.endswith('*') else {'UBYTE': 1, 'BYTE': 1, 'char': 1, 'UWORD': 2, 'WORD': 2, 'ULONG': 4, 'LONG': 4}.get(t, 2)
    taken |= set(range(off, off + sz * cnt))
added = 0
for o in sorted(use):
    if o % 2:
        continue
    c = use[o]
    (size, ty), n = c.most_common(1)[0]
    if n < minu:
        continue
    if any(x in taken for x in range(o, o + size)) or o + size > st['size']:
        continue
    if ty:
        st['fields'].append([o, ty.replace('*', ' *'), 1, 'p_%03x' % o, 'pointer (%d uses)' % n])
    elif size == 4:
        st['fields'].append([o, 'ULONG', 1, 'l_%03x' % o, 'long (%d uses)' % n])
    else:
        st['fields'].append([o, 'UWORD', 1, 'w_%03x' % o, 'word (%d uses)' % n])
    taken |= set(range(o, o + size))
    added += 1
st['fields'].sort()
# compact json: one field per line
txt = json.dumps(spec, indent=1)
txt = re.sub(r'\[\n\s+(-?\d+),\n\s+("[^"]*"),\n\s+(\d+),\n\s+("[^"]*"),\n\s+("[^"]*")\n\s+\]',
             lambda m: '[%s, %s, %s, %s, %s]' % m.groups(), txt)
open(sp, 'w').write(txt + '\n')
print(want, 'members added', added)

#!/usr/bin/env python3
"""Access statistics of the struct members in the Ghidra decompilation:
for every struct/offset, how it is read or written (byte, word, long,
pointer) and an example line.  Used to turn unk_XXX bytes into fields.
usage: field_usage.py [Struct]"""
import os, re, glob, json, sys, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = json.load(open(os.path.join(ROOT, 'tools/structs.json')))
SN = [s['name'] for s in spec['structs']]
names = json.load(open(os.path.join(ROOT, 'tools/names.json')))
gtypes = {names.get(a, ''): t.replace(' ', '').rstrip('*').split('[')[0] for a, t in spec['globals'].items()}
want = sys.argv[1] if len(sys.argv) > 1 else None
use = collections.defaultdict(collections.Counter)
ex = {}
tyrx = re.compile(r'\b(%s)\s*\*\s*(\w+)\s*[;,)]' % '|'.join(SN))
for f in glob.glob(os.path.join(ROOT, 'build/ghidra_full/c/[1-5]*.c')):
    t = open(f).read()
    vt = dict(gtypes)
    for m in tyrx.finditer(t):
        vt[m.group(2)] = m.group(1)
    for m in re.finditer(r'(\*\((\w+ ?\**) ?\*\)\s*&)?\b(\w+)->(unk_([0-9a-f]{3}))', t):
        st = vt.get(m.group(3))
        if not st or (want and st != want):
            continue
        kind = m.group(2) or 'byte'
        key = (st, int(m.group(5), 16))
        use[key][kind] += 1
        if key not in ex:
            ln = t[t.rfind('\n', 0, m.start()) + 1:t.find('\n', m.end())].strip()
            ex[key] = '%s: %s' % (os.path.basename(f)[:-2], ln[:110])
for k in sorted(use):
    print('%-8s +$%03X %-40s %s' % (k[0], k[1], dict(use[k]), ex[k]))

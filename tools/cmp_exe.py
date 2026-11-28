#!/usr/bin/env python3
"""Compare two Amiga executables hunk by hunk: sizes, contents, relocations.
usage: cmp_exe.py ORIG NEW"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hunkfile
a, b = hunkfile.load(sys.argv[1]), hunkfile.load(sys.argv[2])
ok = len(a) == len(b)
print('hunks', len(a), len(b))
for x, y in zip(a, b):
    same_data = x.data == y.data[:len(x.data)] and not y.data[len(x.data):].strip(b'\0')
    ra = {k: sorted(v) for k, v in x.relocs.items()}
    rb = {k: sorted(v) for k, v in y.relocs.items()}
    print(x.idx, x.kind, y.kind, 'alloc', hex(x.alloc), hex(y.alloc), 'data', 'same' if same_data else 'DIFF',
          'relocs', 'same' if ra == rb else 'DIFF')
    if not same_data:
        n = min(len(x.data), len(y.data))
        i = next((i for i in range(n) if x.data[i] != y.data[i]), n)
        print('   first diff at +%x' % i)
    ok &= same_data and ra == rb and x.alloc == y.alloc
print('IDENTICAL (code, data, relocations)' if ok else 'DIFFERENT')
sys.exit(0 if ok else 1)

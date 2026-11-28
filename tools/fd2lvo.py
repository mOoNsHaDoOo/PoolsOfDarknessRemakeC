#!/usr/bin/env python3
"""Build tools/lvo.json from the NDK 1.3 .fd files:
{ "_DOSBase": {"-30": ["Open", "name,accessMode", "D1/D2"], ...}, ... }"""
import sys, os, re, json, glob
out = {}
for fn in sorted(glob.glob(os.path.join(sys.argv[1], '*.FD'))):
    base = None; bias = 0; tab = {}
    for line in open(fn, errors='replace'):
        line = line.strip()
        if line.startswith('##base'):
            base = line.split()[1]
        elif line.startswith('##bias'):
            bias = int(line.split()[1])
        elif line.startswith('##end'):
            break
        elif line.startswith('##') or line.startswith('*') or not line:
            continue
        else:
            m = re.match(r'(\w+)\(([^)]*)\)(?:\(([^)]*)\))?', line)
            if m:
                tab[str(-bias)] = [m[1], m[2], m[3] or '']
                bias += 6
    out[base] = tab
json.dump(out, open(sys.argv[2], 'w'), indent=1)
print({k: len(v) for k, v in out.items()})

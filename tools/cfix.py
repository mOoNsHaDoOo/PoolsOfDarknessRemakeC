#!/usr/bin/env python3
"""After a 'make -k' of the C files: find the functions whose code SAS/C
rejected and append them to c_skip.txt (they stay in assembler)."""
import os, re, glob, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
skip = set()
why = {}             # first error of each function (build/cfix_errors.log)
for log in glob.glob(os.path.join(ROOT, 'build/cobj/*.clog')):
    src = os.path.join(ROOT, 'src', os.path.basename(log)[:-5] + '.c')
    if not os.path.exists(src):
        continue
    if os.path.exists(log.replace('.clog', '.o')) and os.path.getmtime(log.replace('.clog', '.o')) >= os.path.getmtime(src):
        continue
    lines = open(src).read().split('\n')
    # function start lines: ' * FUN_xxxxx   [$xxxxx'
    starts = [(i, int(m.group(1), 16)) for i, l in enumerate(lines)
              for m in [re.match(r' \* \S+\s+\[\$([0-9a-f]+), original module', l)] if m]
    for m in re.finditer(r'^src/\S+ (\d+) Error.*$', open(log, errors='replace').read(), re.M):
        ln = int(m.group(1)) - 1
        f = [a for i, a in starts if i <= ln]
        if f:
            if f[-1] not in skip:
                why[f[-1]] = '%s | %s' % (m.group(0).strip(), lines[ln].strip()[:100])
            skip.add(f[-1])
p = os.path.join(ROOT, 'c_skip.txt')
old = open(p).read() if os.path.exists(p) else '# functions kept in assembler because SAS/C rejects the generated C\n'
open(p, 'w').write(old + ''.join('0x%x\n' % a for a in sorted(skip)))
with open(os.path.join(ROOT, 'build/cfix_errors.log'), 'a') as f:
    f.write(''.join('0x%x %s\n' % (a, w) for a, w in sorted(why.items())))
print('newly skipped', len(skip))

#!/usr/bin/env python3
"""Cross-check callee parameter sizes (frames.json) with what callers pop
right after the call (addq/lea N(sp)).  Lists callees whose parameters
look under-estimated: every caller pops more than the callee reads and
the callee reads nothing, or some caller pops less than the callee reads."""
import sys, os, json, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
from disasm import s16
p = disasm.analyse('orig/pod.exe')
fr = json.load(open('build/frames.json'))
pops = collections.defaultdict(list)
for f, v in fr.items():
    for site, callee, d in v['calls']:
        if not callee:
            continue
        a = int(site, 16)
        i = p.insn[a]
        n = p.insn.get(a + i.size)
        if n is None:
            continue
        mn = n.mnemonic
        o = n.op_str.replace(' ', '')
        if mn.startswith('addq') and o.endswith(',a7'):
            pops[callee].append(n.operands[0].imm)
        elif mn.startswith('lea') and o.endswith('(a7),a7'):
            pops[callee].append(s16(p.w(a + i.size + 2)))
        else:
            pops[callee].append(None)
bad = []
for c, lst in pops.items():
    tot = sum(s for o, s, k in fr.get(c, {}).get('params', []))
    known = [x for x in lst if x is not None]
    if not known:
        continue
    if tot == 0 and min(known) > 0 and None not in lst:
        bad.append((c, 'reads no params, callers pop %s' % sorted(set(known))))
    elif tot > max(known) and all(x is not None for x in lst):
        bad.append((c, 'reads %d bytes, callers pop at most %d' % (tot, max(known))))
for c, why in sorted(bad):
    print(c, why)
print(len(bad), 'suspicious callees')

#!/usr/bin/env python3
"""Cross-check the Capstone analysis against a Ghidra export.

Reports: instruction boundary conflicts, instructions decoded by only one
tool, length disagreements, function entry differences.
usage: crosscheck.py EXE GHIDRA_EXPORT_DIR [report.txt]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm
p = disasm.analyse(sys.argv[1])
gd = sys.argv[2]
gi = {}
for l in open(os.path.join(gd, 'insns.txt')):
    a, n, txt = l.split(' ', 2)
    a = int(a, 16)
    if p.in_code(a):
        gi[a] = (int(n), txt.strip())
gf = {}
for l in open(os.path.join(gd, 'functions.txt')):
    f = l.split()
    a = int(f[0], 16)
    if p.in_code(a):
        gf[a] = f[1]
ci = p.insn
both = set(gi) & set(ci)
lenmis = [a for a in both if gi[a][0] != ci[a].size]
conf = []          # ghidra insn starting inside a capstone insn (or vice versa)
for a in gi:
    o = p.owner.get(a)
    if o is not None and o != a and o in ci:
        conf.append(a)
only_g = sorted(a for a in gi if a not in p.owner)
only_c = sorted(a for a in ci if a not in gi)
cf = set(f for f in p.funcs if f in ci)
out = []
w = out.append
w('Capstone: %d insns, %d functions | Ghidra: %d insns, %d functions' % (len(ci), len(cf), len(gi), len(gf)))
w('common instructions: %d   length disagreements: %d   boundary conflicts: %d' % (len(both), len(lenmis), len(conf)))
w('instructions only in Ghidra (bytes Capstone treats as data): %d' % len(only_g))
w('instructions only in Capstone (code Ghidra did not reach): %d' % len(only_c))
w('functions only in Ghidra: %d   only in Capstone: %d   common: %d' % (len(set(gf) - cf), len(cf - set(gf)), len(cf & set(gf))))
for a in sorted(lenmis)[:40]:
    w('  LEN %06x capstone %d %s %s | ghidra %d %s' % (a, ci[a].size, ci[a].mnemonic, ci[a].op_str, gi[a][0], gi[a][1]))
for a in sorted(conf)[:40]:
    o = p.owner[a]
    w('  CONFLICT ghidra %06x %s inside capstone %06x %s %s' % (a, gi[a][1], o, ci[o].mnemonic, ci[o].op_str))
for a in only_g[:60]:
    w('  ONLY-GHIDRA %06x %s' % (a, gi[a][1]))
for a in sorted(set(gf) - cf)[:60]:
    w('  GHIDRA-FUNC %06x %s' % (a, gf[a]))
txt = '\n'.join(out)
print(txt)
if len(sys.argv) > 3:
    open(sys.argv[3], 'w').write(txt + '\n')

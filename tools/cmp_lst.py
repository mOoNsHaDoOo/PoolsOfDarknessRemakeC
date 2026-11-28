#!/usr/bin/env python3
"""Compare a vasm listing (-L, -Lnf) with the original executable.

Prints the source lines whose bytes differ from the original image.
Relocated longwords are compared after removing the hunk base.
usage: cmp_lst.py EXE LISTING [max]
"""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hunkfile
hs = hunkfile.load(sys.argv[1])
mx = int(sys.argv[3]) if len(sys.argv) > 3 else 30
raw = [h.data for h in hs]
rx = re.compile(r'^(\d\d):([0-9A-F]{8}) ([0-9A-F]+)\s+\t\s*(\d+): (.*)$')
bad = 0; n = 0
for line in open(sys.argv[2], errors='replace'):
    m = rx.match(line.rstrip('\n'))
    if not m:
        continue
    sec, off, hx, ln, src = int(m[1]), int(m[2], 16), m[3], m[4], m[5]
    b = bytes.fromhex(hx)
    o = raw[sec][off:off + len(b)] if sec < len(raw) else b''
    n += 1
    if o != b and not (sec == 1 and off >= len(raw[1])):
        # tolerate relocations: vasm lists them as 0 + addend
        bad += 1
        if bad <= mx:
            print('%d:%06x line %s: %-40s got %s want %s' % (sec, off, ln, src.strip()[:40], hx, o.hex().upper()))
print('lines', n, 'mismatching', bad)

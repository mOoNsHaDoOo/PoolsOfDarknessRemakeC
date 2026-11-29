#!/usr/bin/env python3
"""Boot build/pod in FS-UAE (headless) and decide whether it reaches the
intro: no screenshot may show the red Guru box and at least one of them
must be a picture (many colours).  The emulator runs in real time, so the
intro can be in a fade (few colours) at any given moment: hence a
screenshot every 10 seconds and the best one counts.  exit 0 = good.
usage: uae_check.py [EXE] [OUTDIR]"""
import sys, os, subprocess, shutil
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build/pod')
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build/uae/check')
hd = os.path.join(ROOT, 'build/uae/hd')
shutil.copy(exe, os.path.join(hd, 'pod'))
subprocess.run([os.path.join(ROOT, 'tools/uae_hd.sh'), hd, out, '70', '10'], capture_output=True)
ok = True
shots = sorted(f for f in os.listdir(out) if f.startswith('shot_'))
for f in shots:
    t = f[5:8]
    im = Image.open(os.path.join(out, 'shot_%s.png' % t)).convert('RGB')
    px = im.load()
    red = sum(1 for x in range(0, im.width, 4) for y in range(0, 80, 2) if px[x, y][0] > 200 and px[x, y][1] < 60)
    if red > 50:
        ok = False
cols = max(len(set(Image.open(os.path.join(out, f)).convert('RGB').getdata()))
           for f in shots if int(f[5:8]) >= 20) if shots else 0
print('guru' if not ok else 'ok', 'colours', cols)
sys.exit(0 if ok and cols > 1000 else 1)

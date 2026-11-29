#!/usr/bin/env python3
"""Boot build/pod in FS-UAE (headless) and decide whether it reaches the
intro: the 3 screenshots must not show the red Guru box and the last one
must be a picture (many colours).  exit 0 = good.
usage: uae_check.py [EXE] [OUTDIR]"""
import sys, os, subprocess, shutil
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build/pod')
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build/uae/check')
hd = os.path.join(ROOT, 'build/uae/hd')
shutil.copy(exe, os.path.join(hd, 'pod'))
subprocess.run([os.path.join(ROOT, 'tools/uae_hd.sh'), hd, out, '60', '20'], capture_output=True)
ok = True
for t in ('020', '040', '060'):
    im = Image.open(os.path.join(out, 'shot_%s.png' % t)).convert('RGB')
    px = im.load()
    red = sum(1 for x in range(0, im.width, 4) for y in range(0, 80, 2) if px[x, y][0] > 200 and px[x, y][1] < 60)
    if red > 50:
        ok = False
cols = len(set(Image.open(os.path.join(out, 'shot_060.png')).convert('RGB').getdata()))
print('guru' if not ok else 'ok', 'colours', cols)
sys.exit(0 if ok and cols > 1000 else 1)

#!/usr/bin/env python3
"""Boot build/pod in FS-UAE (headless) and decide whether it reaches the
intro: no screenshot may show the red Guru box and at least one of them
must be a picture (many colours).  The emulator runs in real time, so the
intro can be in a fade (few colours) at any given moment: hence a
screenshot every 10 seconds and the best one counts.  exit 0 = good.
usage: uae_check.py [EXE] [OUTDIR]

Phase 7: a run with no Guru whose screenshots are all of one colour (FS-UAE
or Xvfb not ready: "colours 1", seen on the first run after a while) is
tried again, up to UAE_CHECK_TRIES times (default 3); a Guru is never
retried.  The display is DISPLAY_NUM, as for tools/uae_hd.sh.

Phase 8: tools/uae_hd.sh now checks the start itself (its own X server,
FS-UAE's window, no OpenGL failure; it starts FS-UAE again if needed) and
says so on stderr, printed here; the retries here are only a last resort."""
import sys, os, subprocess, shutil
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build/pod')
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build/uae/check')
hd = os.path.join(ROOT, 'build/uae/hd')
tries = int(os.environ.get('UAE_CHECK_TRIES', '3'))


def run_once():
    """(no guru, most colours of a screenshot from 20 s on, number of shots)"""
    r = subprocess.run([os.path.join(ROOT, 'tools/uae_hd.sh'), hd, out, '70', '10'],
                       capture_output=True, text=True)
    for line in r.stderr.splitlines():          # (phase 8: what the start did)
        if line.startswith('uae_hd:'):
            print(line)
    if r.returncode == 2:
        return True, 0, 0
    ok = True
    shots = sorted(f for f in os.listdir(out) if f.startswith('shot_'))
    for f in shots:
        im = Image.open(os.path.join(out, f)).convert('RGB')
        px = im.load()
        red = sum(1 for x in range(0, im.width, 4) for y in range(0, 80, 2)
                  if px[x, y][0] > 200 and px[x, y][1] < 60)
        if red > 50:
            ok = False
    late = [f for f in shots if int(f[5:8]) >= 20]
    cols = max(len(Image.open(os.path.join(out, f)).convert('RGB').getcolors(1 << 24) or [])
               for f in late) if late else 0
    return ok, cols, len(shots)


shutil.copy(exe, os.path.join(hd, 'pod'))
for attempt in range(1, tries + 1):
    ok, cols, count = run_once()
    if not ok or cols > 1000 or attempt == tries:
        break
    print('colours %d in %d screenshots (attempt %d): the emulator was not ready, again'
          % (cols, count, attempt))
print('guru' if not ok else 'ok' if cols > 1000 else 'fail', 'colours', cols)
sys.exit(0 if ok and cols > 1000 else 1)

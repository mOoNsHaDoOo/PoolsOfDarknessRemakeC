#!/usr/bin/env python3
"""Find C functions that break the game in FS-UAE although the
differential test accepts them (e.g. timing/hardware behaviour).

Bisection over c_funcs.txt: build with a subset of the C functions (the
others forced back to assembler through a temporary skip list), boot in
FS-UAE (tools/uae_check.py), narrow down.  Prints the culprits.
usage: bisect_uae.py"""
import os, subprocess, sys, signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
allc = [l.split()[0] for l in open('c_funcs.txt') if l.strip() and not l.startswith('#')]
manual = {l.split()[0] for l in open('c_manual.txt') if l.strip() and not l.startswith('#')} \
    if os.path.exists('c_manual.txt') else set()
cands = [a for a in allc if a not in manual]
base_skip = open('c_skip.txt').read()
# killed (pkill, timeout): raise SystemExit so that the finally clause below
# puts the original c_skip.txt back
signal.signal(signal.SIGTERM, lambda *a: sys.exit(1))


def build(enabled):
    off = [a for a in cands if a not in enabled]
    open('c_skip.txt', 'w').write(base_skip + ''.join('%s  # bisect\n' % a for a in off))
    try:
        for _ in range(5):
            subprocess.run('python3 -I tools/ghidra2c.py >/dev/null; '
                           'make -k -j3 $(ls src/*.c | sed "s#src/\\(.*\\)\\.c#build/cobj/\\1.o#") >/dev/null 2>&1',
                           shell=True)
            r = subprocess.run(['python3', '-I', 'tools/cfix.py'], capture_output=True, text=True)
            if r.stdout.strip().endswith(' 0'):
                break
        subprocess.run('rm -f asm/m*.asm asm/data*.asm build/pod build/pod.with && '
                       'python3 -I tools/modules.py orig/pod.exe asm --names tools/names.json '
                       '--cfuncs c_funcs.txt >/dev/null && make -j3 > build/bisect_make.log 2>&1', shell=True, check=True)
        r = subprocess.run(['python3', 'tools/uae_check.py'], capture_output=True, text=True)
        print('  %d functions in C: %s' % (len(enabled), r.stdout.strip()), flush=True)
        if r.returncode == 0:
            # remember the largest configuration that boots in FS-UAE
            gs = 'build/good_set.txt'
            old_n = sum(1 for _ in open(gs)) if os.path.exists(gs) else -1
            if len(enabled) > old_n:
                open(gs, 'w').write(''.join(a + '\n' for a in enabled))
        return r.returncode == 0
    finally:
        open('c_skip.txt', 'w').write(base_skip)


# GOOD_PREFIX=n: the first n candidates are already known to work
n0 = int(os.environ.get('GOOD_PREFIX', '0'))
good, bad = list(cands[:n0]), list(cands[n0:])
culprits = []
if build(good + bad):
    print('everything works'); bad = []
# invariant: good passes, good + bad fails
while bad:
    if len(bad) == 1:
        culprits.append(bad[0]); print('culprit', bad[0], flush=True)
        break
    h1, h2 = bad[:len(bad) // 2], bad[len(bad) // 2:]
    if build(good + h1):
        good += h1; bad = h2
    else:
        bad = h1
print('culprits:', culprits)

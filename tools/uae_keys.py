#!/usr/bin/env python3
"""Type a POD_KEYS script into FS-UAE running on an Xvfb display (phase 5,
docs/PORTING.md): the same words drive the host build (POD_KEYS) and the
Amiga build, so the two reach the same screens.

usage: uae_keys.py DISPLAY OUTDIR SCRIPT
(tools/uae_hd.sh runs it with its KEYSCRIPT argument; a SCRIPT starting
with @ is read from that file.)

The keys go through the XTEST extension of the X server (libXtst, with
ctypes), with the pointer in the FS-UAE window so that it has the focus;
FS-UAE passes them to the Amiga keyboard by position (US layout).  Words
as in POD_KEYS (host/events.c):
  a 1 / ?  space return enter esc bs del tab up down left right
  f1..f10 kp0..kp9 kp. kp-  S-x C-x A-x  t:text  w500
  wk        no input wait can be seen in the emulator: waits 1000 ms
  ws ws2000 wait until the screen has not changed for 2000 ms (1500 for
            ws; at most 60 s), as on the host
  shot:NAME the X screen is saved as OUTDIR/NAME.png (ImageMagick import)
  m.. lc rc ld lu rd ru quit   ignored (the Amiga mouse is not driven)
A key is held 40 ms and words are 100 ms apart, as on the host.
"""
import ctypes
import hashlib
import os
import subprocess
import sys
import time

UNSHIFTED = "`1234567890-=\\qwertyuiop[]asdfghjkl;'zxcvbnm,./"
SHIFTED = '~!@#$%^&*()_+|QWERTYUIOP{}ASDFGHJKL:"ZXCVBNM<>?'
KEYSYM_OF_CHAR = {
    '`': 'grave', '-': 'minus', '=': 'equal', '\\': 'backslash', '[': 'bracketleft',
    ']': 'bracketright', ';': 'semicolon', "'": 'apostrophe', ',': 'comma',
    '.': 'period', '/': 'slash',
}
NAMED = {
    'space': 'space', 'return': 'Return', 'ret': 'Return', 'enter': 'KP_Enter',
    'esc': 'Escape', 'bs': 'BackSpace', 'del': 'Delete', 'tab': 'Tab', 'up': 'Up',
    'down': 'Down', 'left': 'Left', 'right': 'Right', 'kp.': 'KP_Decimal',
    'kp-': 'KP_Subtract',
}
NAMED.update({'kp%d' % i: 'KP_%d' % i for i in range(10)})
NAMED.update({'f%d' % i: 'F%d' % i for i in range(1, 11)})
MODS = {'S': 'Shift_L', 'C': 'Control_L', 'A': 'Alt_L'}
HOLD, GAP = 0.040, 0.100


class X:
    def __init__(self, display):
        self.x11 = ctypes.CDLL('libX11.so.6')
        self.xtst = ctypes.CDLL('libXtst.so.6')
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        self.x11.XStringToKeysym.restype = ctypes.c_ulong
        self.x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
        self.x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XFlush.argtypes = [ctypes.c_void_p]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint,
                                                ctypes.c_int, ctypes.c_ulong]
        self.xtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int,
                                                   ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
        self.d = self.x11.XOpenDisplay(display.encode())
        if not self.d:
            raise SystemExit('uae_keys: cannot open display %s' % display)

    def code(self, keysym):
        k = self.x11.XStringToKeysym(keysym.encode())
        c = self.x11.XKeysymToKeycode(self.d, k)
        if not c:
            raise SystemExit('uae_keys: no key code for %s' % keysym)
        return c

    def key(self, keysym, down):
        self.xtst.XTestFakeKeyEvent(self.d, self.code(keysym), 1 if down else 0, 0)
        self.x11.XFlush(self.d)

    def move(self, x, y):
        self.xtst.XTestFakeMotionEvent(self.d, -1, x, y, 0)
        self.x11.XFlush(self.d)


def char_keysym(c):
    """(keysym, shift) of a character on a US keyboard"""
    if c in SHIFTED:
        base, shift = UNSHIFTED[SHIFTED.index(c)], True
    elif c in UNSHIFTED:
        base, shift = c, False
    else:
        raise SystemExit('uae_keys: no key for %r' % c)
    return KEYSYM_OF_CHAR.get(base, base), shift


def press(x, keysym, mods):
    for m in mods:
        x.key(m, True)
    x.key(keysym, True)
    time.sleep(HOLD)
    x.key(keysym, False)
    for m in reversed(mods):
        x.key(m, False)
    time.sleep(GAP)


def grab(display):
    r = subprocess.run(['import', '-window', 'root', 'rgb:-'], capture_output=True,
                       env=dict(os.environ, DISPLAY=display), check=False)
    return hashlib.md5(r.stdout).digest()


def wait_still(display, ms):
    start = changed = time.time()
    last = grab(display)
    while time.time() - start < 60:
        time.sleep(0.25)
        cur = grab(display)
        if cur != last:
            last, changed = cur, time.time()
        elif time.time() - changed >= ms / 1000.0:
            break
    time.sleep(GAP)


def run(display, outdir, script):
    x = X(display)
    x.move(400, 300)                    # the focus follows the pointer
    for word in script.split():
        if word == 'wk':
            time.sleep(1.0)
        elif word[:2] == 'ws' and (word[2:] == '' or word[2:].isdigit()):
            wait_still(display, int(word[2:] or 1500))
        elif word[0] == 'w' and word[1:].isdigit():
            time.sleep(int(word[1:]) / 1000.0)
        elif word.startswith('shot:'):
            subprocess.run(['import', '-window', 'root',
                            os.path.join(outdir, word[5:] + '.png')],
                           env=dict(os.environ, DISPLAY=display), check=False)
            print('uae_keys: shot', word[5:], flush=True)
        elif word.startswith('t:'):
            for c in word[2:]:
                k, shift = char_keysym(c)
                press(x, k, ['Shift_L'] if shift else [])
        elif word in ('lc', 'rc', 'ld', 'lu', 'rd', 'ru', 'quit') or (
                word[0] == 'm' and ',' in word):
            print('uae_keys: ignored', word, flush=True)
        else:
            mods = []
            p = word
            while len(p) > 2 and p[1] == '-' and p[0] in MODS:
                mods.append(MODS[p[0]])
                p = p[2:]
            if p in NAMED:
                press(x, NAMED[p], mods)
            elif len(p) == 1:
                k, shift = char_keysym(p)
                press(x, k, mods + (['Shift_L'] if shift else []))
            else:
                raise SystemExit('uae_keys: unknown word %r' % word)


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    script = sys.argv[3]
    if script.startswith('@'):
        with open(script[1:]) as f:
            script = ' '.join(line.split('#')[0] for line in f)
    run(sys.argv[1], sys.argv[2], script)
    return 0


if __name__ == '__main__':
    sys.exit(main())

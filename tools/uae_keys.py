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
  m160,100  the Amiga pointer goes to x 160, y 100 of the screen
  lc rc     a click of the left / right button where the pointer is
  ld lu rd ru  left / right button down / up
  quit      ignored
A key (or a click) is held 40 ms and words are 100 ms apart, as on the host.

The mouse: with the input not grabbed FS-UAE passes the moves of the X
pointer inside its window to the Amiga mouse as relative moves, one count
per X pixel (mouse_speed 100), and Intuition moves its pointer one lowres
pixel per two counts, both ways (PointerTicks 1 and no acceleration in
devs/system-configuration).  The pointer is clamped to the screen, so the
first m word sweeps the X pointer to the bottom right of the window and
back to X_ORIGIN, which leaves the Amiga pointer at 0,0; from then on
Amiga x, y is X_ORIGIN + 2 * (x, y).  The X pointer moves in steps of at
most STEP pixels, one per STEP_S seconds, so that no move is lost or
clipped (FS-UAE clips a move to -128..127, the Amiga counters are 8 bits
per frame).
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
X_ORIGIN = (24, 30)             # X pixel of the Amiga pointer at 0,0
X_FAR = (776, 590)              # the window of FS-UAE is 768x576 at 16,22
STEP, STEP_S = 16, 0.025
BUTTONS = {'l': 1, 'r': 3}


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
        self.xtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint,
                                                   ctypes.c_int, ctypes.c_ulong]
        self.d = self.x11.XOpenDisplay(display.encode())
        if not self.d:
            raise SystemExit('uae_keys: cannot open display %s' % display)
        self.pos = (0, 0)
        self.homed = False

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
        self.pos = (x, y)

    def button(self, number, down):
        self.xtst.XTestFakeButtonEvent(self.d, number, 1 if down else 0, 0)
        self.x11.XFlush(self.d)

    def glide(self, tx, ty):
        """the X pointer to tx, ty in small steps"""
        x, y = self.pos
        while (x, y) != (tx, ty):
            x += max(-STEP, min(STEP, tx - x))
            y += max(-STEP, min(STEP, ty - y))
            self.move(x, y)
            time.sleep(STEP_S)
        time.sleep(GAP)

    def amiga_move(self, ax, ay):
        """the Amiga pointer to ax, ay (lowres pixels of the screen)"""
        if not self.homed:
            self.glide(*X_FAR)
            self.glide(*X_ORIGIN)
            self.homed = True
        ax, ay = max(0, min(319, ax)), max(0, min(199, ay))
        self.glide(X_ORIGIN[0] + 2 * ax, X_ORIGIN[1] + 2 * ay)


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
        elif word in ('lc', 'rc', 'ld', 'lu', 'rd', 'ru'):
            if word[1] != 'u':
                x.button(BUTTONS[word[0]], True)
                time.sleep(HOLD)
            if word[1] != 'd':
                x.button(BUTTONS[word[0]], False)
            time.sleep(GAP)
        elif word[0] == 'm' and ',' in word:
            ax, ay = word[1:].split(',')
            x.amiga_move(int(ax), int(ay))
        elif word == 'quit':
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

#!/usr/bin/env python3
"""Compare screens of the host build with screens of FS-UAE (phase 5,
docs/PORTING.md).

A screen is one of:
  * a host frame: 320x200 BMP (POD_KEYS "shot:NAME", POD_SHOTS, POD_SCREENSHOT);
  * an FS-UAE shot: the 800x620 root window of Xvfb grabbed by
    tools/uae_hd.sh (shot_NNN.png or a KEYSCRIPT "shot:NAME"); the Amiga
    picture is in it scaled by 32/15 with its pixel (0, 0) at 58.6, 37.0
    (found with --calibrate on the SSI title); every Amiga pixel is read at
    its centre;
  * any other image whose size is a multiple of 320x200 (scaled down).

Two pixels differ when a channel differs by more than TOLERANCE (16 of
255, less than one step of the $0RGB palette of the Amiga): the emulator
blurs the edges of the picture a little.  The Amiga pointer, which FS-UAE
draws as a sprite at the top left corner (the host draws it as the SDL
cursor, outside the frame), is not compared: the box POINTER_BOX
(--mask adds boxes, --no-mask compares everything).

usage:
  screen_compare.py A B [-o diff.png]          one pair
  screen_compare.py --dirs DIR_A DIR_B [-o OUTDIR] [--names a,b,...]
                                               every NAME present in both
  screen_compare.py --match DIR_A DIR_B [-o OUTDIR]
                                               for every screen of DIR_A the most
                                               alike of DIR_B (timed screens such
                                               as the intro, from POD_SHOTS and
                                               uae_hd.sh INTERVAL shots; numpy)
  screen_compare.py --calibrate HOST.bmp UAE.png
  screen_compare.py --convert UAE.png OUT.png  the 320x200 Amiga picture

For every pair it prints the percentage of pixels that differ and the
bounding box of the differences; -o writes A | B | diff side by side,
twice the size (in the diff, equal pixels are A darkened, differing ones
red).  Exit code: 0 if every pair is under --max (default 0.0 %), else 1.
"""
import argparse
import os
import sys

from PIL import Image

W, H = 320, 200
UAE_SIZE = (800, 620)
UAE_SCALE = 32.0 / 15.0
UAE_ORIGIN = (58.6, 37.0)
EXTS = ('.bmp', '.png')
TOLERANCE = 16
POINTER_BOX = (0, 0, 16, 8)    # the explore pointer is 16 pixels wide


def quant(c):
    return ((c[0] + 8) // 17, (c[1] + 8) // 17, (c[2] + 8) // 17)


def load(path, uae_map=None):
    """the screen as a 320x200 RGB image"""
    im = Image.open(path).convert('RGB')
    if im.size == (W, H):
        return im
    if im.size == UAE_SIZE:
        scale, ox, oy = uae_map or (UAE_SCALE, UAE_ORIGIN[0], UAE_ORIGIN[1])
        src = im.load()
        out = Image.new('RGB', (W, H))
        dst = out.load()
        for y in range(H):
            sy = int(oy + (y + 0.5) * scale)
            for x in range(W):
                dst[x, y] = src[int(ox + (x + 0.5) * scale), sy]
        return out
    if im.size[0] % W == 0 and im.size[1] % H == 0:
        return im.resize((W, H), Image.NEAREST)
    raise SystemExit('%s: size %dx%d is not a known screen' % ((path,) + im.size))


def differ(c, d):
    return (abs(c[0] - d[0]) > TOLERANCE or abs(c[1] - d[1]) > TOLERANCE
            or abs(c[2] - d[2]) > TOLERANCE)


def compare(a, b, ignore=()):
    """(percentage of differing pixels, bounding box or None, mask)"""
    pa, pb = a.load(), b.load()
    mask = [[False] * W for _ in range(H)]
    skip = [[False] * W for _ in range(H)]
    for x0, y0, x1, y1 in ignore:
        for y in range(max(y0, 0), min(y1 + 1, H)):
            for x in range(max(x0, 0), min(x1 + 1, W)):
                skip[y][x] = True
    n = 0
    box = None
    for y in range(H):
        for x in range(W):
            if not skip[y][x] and differ(pa[x, y], pb[x, y]):
                mask[y][x] = True
                n += 1
                if box is None:
                    box = [x, y, x, y]
                else:
                    box = [min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)]
    return 100.0 * n / (W * H), box, mask


def diff_image(a, b, mask, path):
    d = Image.new('RGB', (W, H))
    pa, pd = a.load(), d.load()
    for y in range(H):
        for x in range(W):
            if mask[y][x]:
                pd[x, y] = (255, 0, 0)
            else:
                c = pa[x, y]
                pd[x, y] = (c[0] // 3, c[1] // 3, c[2] // 3)
    out = Image.new('RGB', (3 * W + 8, H), (255, 255, 255))
    out.paste(a, (0, 0))
    out.paste(b, (W + 4, 0))
    out.paste(d, (2 * W + 8, 0))
    out = out.resize((out.size[0] * 2, H * 2), Image.NEAREST)
    out.save(path)


IGNORE = [POINTER_BOX]


def report(name, a_path, b_path, out, uae_map):
    a, b = load(a_path, uae_map), load(b_path, uae_map)
    pct, box, mask = compare(a, b, IGNORE)
    where = 'box %d,%d-%d,%d' % tuple(box) if box else 'identical'
    print('%-30s %7.3f%%  %s' % (name, pct, where))
    if out:
        diff_image(a, b, mask, out)
    return pct


def screens_in(d):
    found = {}
    for f in sorted(os.listdir(d)):
        base, ext = os.path.splitext(f)
        if ext.lower() in EXTS:
            found.setdefault(base, os.path.join(d, f))
    return found


def match(dir_a, dir_b, out, uae_map):
    """for each screen of dir_a, the screen of dir_b with fewest differences"""
    import numpy as np
    sa, sb = screens_in(dir_a), screens_in(dir_b)
    names_b = sorted(sb)
    arr_b = np.stack([np.asarray(load(sb[n], uae_map), dtype=np.int16) for n in names_b])
    keep = np.ones((H, W), dtype=bool)
    for x0, y0, x1, y1 in IGNORE:
        keep[max(y0, 0):y1 + 1, max(x0, 0):x1 + 1] = False
    worst = 0.0
    if out:
        os.makedirs(out, exist_ok=True)
    for n in sorted(sa):
        a = np.asarray(load(sa[n], uae_map), dtype=np.int16)
        bad = (np.abs(arr_b - a) > TOLERANCE).any(axis=3) & keep
        counts = bad.reshape(len(names_b), -1).sum(axis=1)
        i = int(counts.argmin())
        worst = max(worst, report('%s ~ %s' % (n, names_b[i]), sa[n], sb[names_b[i]],
                                  os.path.join(out, n + '.png') if out else None, uae_map))
    return worst


def calibrate(host_path, uae_path):
    """the scale and origin that best map an FS-UAE shot on a host frame"""
    hp = load(host_path).load()
    up = Image.open(uae_path).convert('RGB').load()

    def score(scale, ox, oy, step):
        if ox < 0 or oy < 0 or ox + W * scale >= UAE_SIZE[0] or oy + H * scale >= UAE_SIZE[1]:
            return -1
        m = 0
        for y in range(step // 3, H, step):
            sy = int(oy + (y + 0.5) * scale)
            for x in range(step // 2, W, step):
                if quant(hp[x, y]) == quant(up[int(ox + (x + 0.5) * scale), sy]):
                    m += 1
        return m

    best = max((score(UAE_SCALE, ox, oy, 20), ox, oy) for ox in range(0, 120) for oy in range(0, 90))
    cands = [(score(UAE_SCALE * (1 + k / 400.0), best[1] + dx / 10.0, best[2] + dy / 10.0, 4),
              UAE_SCALE * (1 + k / 400.0), best[1] + dx / 10.0, best[2] + dy / 10.0)
             for k in range(-2, 3) for dx in range(-12, 13, 2) for dy in range(-12, 13, 2)]
    m, scale, ox, oy = max(cands)
    pct = report('calibrated', host_path, uae_path, None, (scale, ox, oy))
    print('scale %.5f origin %.1f,%.1f (%.3f%% differ)' % (scale, ox, oy, pct))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('files', nargs='*')
    ap.add_argument('--dirs', nargs=2, metavar=('DIR_A', 'DIR_B'))
    ap.add_argument('--match', nargs=2, metavar=('DIR_A', 'DIR_B'))
    ap.add_argument('--names', help='only these screens (comma separated)')
    ap.add_argument('-o', '--out', help='diff image (one pair) or folder (--dirs)')
    ap.add_argument('--max', type=float, default=0.0, help='largest %% that passes')
    ap.add_argument('--calibrate', action='store_true')
    ap.add_argument('--convert', action='store_true')
    ap.add_argument('--mask', action='append', default=[], metavar='X0,Y0,X1,Y1',
                    help='a box not compared (more than one may be given)')
    ap.add_argument('--no-mask', action='store_true', help='compare the pointer box too')
    ap.add_argument('--uae-map', help='scale,x,y instead of the built-in mapping')
    args = ap.parse_args()
    uae_map = tuple(float(v) for v in args.uae_map.split(',')) if args.uae_map else None
    if args.no_mask:
        del IGNORE[:]
    IGNORE.extend(tuple(int(v) for v in m.split(',')) for m in args.mask)
    if args.calibrate:
        calibrate(args.files[0], args.files[1])
        return 0
    if args.convert:
        load(args.files[0], uae_map).save(args.files[1])
        return 0
    worst = 0.0
    if args.match:
        worst = match(args.match[0], args.match[1], args.out, uae_map)
    elif args.dirs:
        sa, sb = screens_in(args.dirs[0]), screens_in(args.dirs[1])
        names = [n for n in sa if n in sb]
        if args.names:
            names = [n for n in args.names.split(',') if n in sa and n in sb]
        if args.out:
            os.makedirs(args.out, exist_ok=True)
        for n in names:
            out = os.path.join(args.out, n + '.png') if args.out else None
            worst = max(worst, report(n, sa[n], sb[n], out, uae_map))
        missing = sorted(set(sa) ^ set(sb))
        if missing and not args.names:
            print('only in one folder:', ' '.join(missing))
        if not names:
            print('no screen in both folders')
            return 1
    elif len(args.files) == 2:
        worst = report(os.path.basename(args.files[0]), args.files[0], args.files[1],
                       args.out, uae_map)
    else:
        ap.print_help()
        return 2
    return 0 if worst <= args.max else 1


if __name__ == '__main__':
    sys.exit(main())

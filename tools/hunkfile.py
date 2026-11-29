"""AmigaDOS hunk executable loader.

Parses HUNK_HEADER / CODE / DATA / BSS / RELOC32 / END and produces a
flat relocated memory image at fixed base addresses so that both
Capstone and Ghidra see the same addresses.
"""
import struct

HUNK_CODE, HUNK_DATA, HUNK_BSS = 0x3E9, 0x3EA, 0x3EB
HUNK_RELOC32, HUNK_END, HUNK_SYMBOL, HUNK_DEBUG = 0x3EC, 0x3F2, 0x3F0, 0x3F1

# Fixed load addresses (chosen so code/data never overlap)
BASES = (0x00010000, 0x00070000, 0x00080000)


class Hunk:
    def __init__(self, idx, kind, alloc):
        self.idx, self.kind, self.alloc = idx, kind, alloc
        self.data = b''
        self.relocs = {}          # target hunk -> [offsets]
        self.base = BASES[idx]

    @property
    def end(self):
        return self.base + self.alloc


def load(path):
    d = open(path, 'rb').read()
    p = 0

    def u():
        nonlocal p
        v = struct.unpack('>I', d[p:p + 4])[0]
        p += 4
        return v
    assert u() == 0x3F3, 'not a hunk executable'
    while u():
        pass
    n = u(); first = u(); last = u()
    sizes = [(u() & 0x3FFFFFFF) * 4 for _ in range(last - first + 1)]
    hunks = []
    cur = None
    while p < len(d):
        t = u() & 0x3FFFFFFF
        if t in (HUNK_CODE, HUNK_DATA, HUNK_BSS):
            cur = Hunk(len(hunks), {HUNK_CODE: 'CODE', HUNK_DATA: 'DATA', HUNK_BSS: 'BSS'}[t],
                       sizes[len(hunks)])
            sz = u() * 4
            if t != HUNK_BSS:
                cur.data = d[p:p + sz]; p += sz
            cur.filesize = sz if t != HUNK_BSS else 0
            hunks.append(cur)
        elif t == HUNK_RELOC32:
            while True:
                c = u()
                if not c:
                    break
                tgt = u()
                cur.relocs.setdefault(tgt, []).extend(u() for _ in range(c))
        elif t in (0x3F7, 0x3FC):          # HUNK_DREL32 / RELOC32SHORT (16-bit counts)
            while True:
                c = struct.unpack('>H', d[p:p + 2])[0]; p += 2
                if not c:
                    break
                tgt = struct.unpack('>H', d[p:p + 2])[0]; p += 2
                cur.relocs.setdefault(tgt, []).extend(
                    struct.unpack('>%dH' % c, d[p:p + 2 * c])); p += 2 * c
            if p & 2:
                p += 2
        elif t == HUNK_END:
            pass
        elif t == HUNK_SYMBOL:
            cur.symbols = getattr(cur, 'symbols', {})
            while True:
                c = u()
                if not c:
                    break
                nm = d[p:p + c * 4].rstrip(b'\0').decode('latin1'); p += c * 4
                cur.symbols[nm] = u()
        elif t == HUNK_DEBUG:
            c = u(); p += c * 4
        else:
            raise ValueError('unknown hunk %x at %d' % (t, p))
    return hunks


def image(hunks):
    """Return (bytearray image starting at BASES[0], set of reloc addresses)."""
    top = max(h.end for h in hunks)
    img = bytearray(top - BASES[0])
    relocaddr = {}
    for h in hunks:
        o = h.base - BASES[0]
        img[o:o + len(h.data)] = h.data
    for h in hunks:
        for tgt, offs in h.relocs.items():
            for off in offs:
                a = h.base + off - BASES[0]
                v = struct.unpack('>I', img[a:a + 4])[0] + hunks[tgt].base
                img[a:a + 4] = struct.pack('>I', v)
                relocaddr[h.base + off] = tgt
    return img, relocaddr


if __name__ == '__main__':
    import sys
    hs = load(sys.argv[1])
    for h in hs:
        print(h.idx, h.kind, hex(h.base), hex(h.alloc), len(h.data),
              {k: len(v) for k, v in h.relocs.items()})
    if len(sys.argv) > 2:
        img, _ = image(hs)
        open(sys.argv[2], 'wb').write(img)

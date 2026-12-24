#!/usr/bin/env python3
"""tools/check_records.py: the files written by the host build compared
with the files of the Amiga, field by field (docs/PORTING.md, phase 3,
records and saved games).

    python3 tools/check_records.py <SAVE folder> [ORIGINAL WRITTEN ...]

With only the folder, the pairs that the records test of the host
(POD_TEST_RECORDS=1, host/records_test.c) writes there: HOPE.pc,
SAVGAMA.PTY and VaultA.DAT against T_*, T_* against T2_*, and the vault
the test fills, T_VaultX.DAT against T2_VaultX.DAT.  Otherwise
the pairs given: a character (.pc), a saved game (.pty) or a vault (.dat),
by the extension.

The files are read with the layout of tools/structs.json (Player, Item,
Effect; big-endian, pointers of 4 bytes) and the layout the game writes:
a character is the Player record (its item pointer holds the number of
items, its effect pointer is non zero when effects follow), each item
from Item.type on (ITEM_DISK_SIZE bytes; the items of a bundle follow
it), then the effects (Effect.next non zero: another one follows).  A
saved game is the 1024 bytes of the ECL variables, the position, the game
modes, the wall set and slot, the number of members and their characters,
padded to 10828 bytes; a vault the money (3 longs), a header (marker,
number of items) and the items, padded to 200 records.  The padding is
whatever memory follows the item table and is not compared.

Numbers must be equal; pointers only zero or non zero, as the addresses
differ between two programs (the item count of a character exactly).
Prints the differences; exit code 1 if there are any.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
STRUCTS = {s['name']: s for s in json.load(open(os.path.join(HERE, 'structs.json')))['structs']}
SIZES = {'UBYTE': 1, 'BYTE': 1, 'char': 1, 'UWORD': 2, 'WORD': 2, 'ULONG': 4,
         'AbilityScore': 2}
ITEM_TYPE_OFFSET = 0x2e          # Item.type: an item in a file starts here
ITEM_DISK_SIZE = 0x14
IT_BUNDLE = ord('I')
GAMEVARS_SAVED = 0x400
SAVE_FILE_SIZE = 0x2a4c
VAULT_ITEMS = 200


def fields(name, start=0, end=None):
    """(offset in the record, size, count, field name, is a pointer)"""
    s = STRUCTS[name]
    end = s['size'] if end is None else end
    out = []
    for off, typ, count, fname, *_ in s['fields']:
        if start <= off < end:
            ptr = typ.endswith('*')
            out.append((off - start, 4 if ptr else SIZES[typ], count, fname, ptr))
    return out


class Reader:
    def __init__(self, path):
        self.path, self.data, self.pos = path, open(path, 'rb').read(), 0

    def take(self, n, what):
        if self.pos + n > len(self.data):
            raise ValueError('%s: the file ends in %s' % (self.path, what))
        b = self.data[self.pos:self.pos + n]
        self.pos += n
        return b


def decode(rec, flds, label):
    """{label.field[i]: value}; pointers as ('ptr', value)"""
    out = {}
    for off, size, count, name, ptr in flds:
        for i in range(count):
            b = rec[off + i * size:off + (i + 1) * size]
            v = int.from_bytes(b, 'big')
            key = '%s.%s' % (label, name) + ('[%d]' % i if count > 1 else '')
            out[key] = ('ptr', v) if ptr else v
    # the bytes no field names (structs.json leaves out the unknown ones)
    named = set()
    for off, size, count, _, _ in flds:
        named.update(range(off, off + size * count))
    for i in range(len(rec)):
        if i not in named:
            out['%s.byte_%03x' % (label, i)] = rec[i]
    return out


def read_character(r, label):
    out = {}
    pl = r.take(STRUCTS['Player']['size'], 'a character')
    out.update(decode(pl, fields('Player'), label))
    items = int.from_bytes(pl[8:12], 'big')
    out[label + '.items'] = items           # a count, compared exactly
    effects = int.from_bytes(pl[4:8], 'big')
    n = 0
    for i in range(items):
        it = r.take(ITEM_DISK_SIZE, 'an item')
        lab = '%s/item%d' % (label, n)
        out.update(decode(it, fields('Item', ITEM_TYPE_OFFSET, ITEM_TYPE_OFFSET + ITEM_DISK_SIZE),
                          lab))
        n += 1
        if it[0] == IT_BUNDLE:
            for _ in range(it[12]):
                inner = r.take(ITEM_DISK_SIZE, 'an item of a bundle')
                out.update(decode(inner, fields('Item', ITEM_TYPE_OFFSET,
                                                ITEM_TYPE_OFFSET + ITEM_DISK_SIZE),
                                  '%s/item%d' % (label, n)))
                n += 1
    k = 0
    more = effects
    while more:
        ef = r.take(STRUCTS['Effect']['size'], 'an effect')
        out.update(decode(ef, fields('Effect'), '%s/effect%d' % (label, k)))
        more = int.from_bytes(ef[6:10], 'big')
        k += 1
    return out


def read_file(path):
    r = Reader(path)
    ext = os.path.splitext(path)[1].lower()
    out = {}
    if ext == '.pc':
        out.update(read_character(r, 'pc'))
        if r.pos != len(r.data):
            out['trailing bytes'] = len(r.data) - r.pos
    elif ext == '.pty':
        gv = r.take(GAMEVARS_SAVED, 'the ECL variables')
        for i, b in enumerate(gv):
            out['ecl_var[%d]' % (i + 1)] = b
        pos = r.take(6, 'the position')
        for i, b in enumerate(pos):
            out['position[%d]' % i] = b
        out['prev_game_mode'], out['game_mode'] = r.take(2, 'the modes')
        out['wall_set'], out['wall_slot'], members = struct.unpack('>hhh', r.take(6, 'words'))
        out['members'] = members
        for m in range(members):
            out.update(read_character(r, 'member%d' % m))
        out['file size'] = len(r.data)
        if len(r.data) != SAVE_FILE_SIZE:
            out['size'] = 'not %d' % SAVE_FILE_SIZE
    elif ext == '.dat':
        out['money'] = struct.unpack('>3l', r.take(12, 'the money'))
        marker, count = struct.unpack('>HH', r.take(4, 'the header'))
        out['marker'], out['count'] = marker, count
        n = 0
        for i in range(count):
            it = r.take(ITEM_DISK_SIZE, 'an item')
            fl = fields('Item', ITEM_TYPE_OFFSET, ITEM_TYPE_OFFSET + ITEM_DISK_SIZE)
            out.update(decode(it, fl, 'item%d' % n))
            n += 1
            if it[0] == IT_BUNDLE:
                for _ in range(it[12]):
                    out.update(decode(r.take(ITEM_DISK_SIZE, 'a bundle'), fl, 'item%d' % n))
                    n += 1
        out['file size'] = len(r.data)
        if len(r.data) != 16 + VAULT_ITEMS * ITEM_DISK_SIZE:
            out['size'] = 'not %d' % (16 + VAULT_ITEMS * ITEM_DISK_SIZE)
    else:
        raise ValueError('%s: not a character, saved game or vault' % path)
    return out


def same(a, b):
    if isinstance(a, tuple) and isinstance(b, tuple) and a and a[0] == 'ptr':
        return (a[1] != 0) == (b[1] != 0)
    return a == b


def compare(orig, written):
    a, b = read_file(orig), read_file(written)
    diffs = []
    for k in list(a) + [k for k in b if k not in a]:
        if k not in a or k not in b or not same(a[k], b[k]):
            diffs.append('  %s: %s -> %s' % (k, a.get(k, '-'), b.get(k, '-')))
    print('%s %s: %d fields, %s' % (os.path.basename(orig), os.path.basename(written), len(a),
                                     'same' if not diffs else '%d differences' % len(diffs)))
    for d in diffs:
        print(d)
    return not diffs


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    if len(args) == 1:
        d = args[0]
        pairs = []
        for name in ('HOPE.pc', 'SAVGAMA.PTY', 'VaultA.DAT'):
            pairs += [(os.path.join(d, name), os.path.join(d, 'T_' + name)),
                      (os.path.join(d, 'T_' + name), os.path.join(d, 'T2_' + name))]
        # a vault the test fills (money, items, a bundle)
        pairs.append((os.path.join(d, 'T_VaultX.DAT'), os.path.join(d, 'T2_VaultX.DAT')))
    else:
        pairs = list(zip(args[0::2], args[1::2]))
    ok = True
    for a, b in pairs:
        ok &= compare(a, b)
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()

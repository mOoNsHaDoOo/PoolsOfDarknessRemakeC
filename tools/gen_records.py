#!/usr/bin/env python3
"""tools/gen_records.py: the tables that convert the records of the game
files between the layout of the Amiga files and the host structures
(docs/PORTING.md, phase 3, records and saved games).

    python3 tools/gen_records.py build/host/records_table.c

On the host the files of the game stay as the Amiga writes them
(big-endian numbers, int of 16 bits, pointers of 4 bytes, word
alignment); the structures in memory have the layout of the host compiler
(Player 404 bytes in a file, 480 in memory).  For every record listed in
RECORDS the generator reads the C definition of the structure from
include/ (pycparser, with the type machinery of tools/gen_hostdata.py),
flattens it into its numbers and pointers and writes a table: for each
leaf its offset in the file, its offset in memory (an offsetof expression,
so the host compiler gives it), its size in both and its kind.  The
structures that tools/structs.json describes (Player, Item, Effect) are
checked against the sizes there.  host/records.c converts with the
tables.

The output holds no data of the game; it is generated at build time into
build/host/ like hostdata.c.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import gen_hostdata as gh                         # noqa: E402

# id (REC_<id> in include/pod_records.h) -> (struct tag, first field, end
# field): the record in the files is the part of the structure from the
# first field up to (not including) the end field; None: the whole one.
# The ids "Word" and "Long" are a single number (arrays of them).
RECORDS = [
    ('Player', 'Player', None, None),
    ('Item', 'Item', None, None),
    ('ItemDisk', 'Item', 'type', 'contents'),     # ITEM_DISK_SIZE: from Item.type
    ('Effect', 'Effect', None, None),
    ('ImportRecord', 'ImportRecord', None, None),
    ('ItemRecord', 'ItemRecord', None, None),
    ('Word', None, None, None),
    ('Long', None, None, None),
]

KIND_INT, KIND_SIGNED, KIND_PTR = 0, 1, 2


def leaves(t, off, hoff, path):
    """(file offset, host offset, member designator, file size, host size,
    kind, count)"""
    if t.kind == 'int':
        yield off, hoff, path, t.size, t.hsize, KIND_SIGNED if t.signed else KIND_INT, 1
    elif t.kind == 'ptr':
        yield off, hoff, path, 4, 8, KIND_PTR, 1
    elif t.kind == 'array':
        e = t.elem
        if e.kind in ('int', 'ptr'):
            for o, ho, p, s, hs, k, _ in leaves(e, off, hoff, path + '[0]'):
                yield o, ho, path, s, hs, k, t.count
        else:
            for i in range(t.count):
                yield from leaves(e, off + i * e.size, hoff + i * e.hsize,
                                  '%s[%d]' % (path, i))
    elif t.kind == 'struct':
        for name, foff, fhoff, ft in t.fields:
            yield from leaves(ft, off + foff, hoff + fhoff,
                              (path + '.' if path else '') + name)
    else:
        sys.exit('gen_records: %s: a %s cannot be converted' % (path, t.kind))


def merged(fl):
    """Runs of bytes that follow each other in the file and in memory (the
    host layout of the generator) become one entry."""
    out = []
    for f in fl:
        if out and f[3] == 1 and out[-1][3] == 1:
            o, ho, p, s, hs, k, n = out[-1]
            if o + n == f[0] and ho + n == f[1]:
                out[-1] = (o, ho, p, s, hs, KIND_INT, n + f[6])
                continue
        out.append(f)
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    headers = sorted(f for f in os.listdir(os.path.join(ROOT, 'include')) if f.endswith('.h'))
    all_h = ('#include <stdarg.h>\n#include <stddef.h>\n#include "pod.h"\n'
             + ''.join('#include "%s"\n' % h for h in headers))
    hdr = gh.Unit('include/*.h', gh.parse(gh.preprocess(all_h, 'headers'), 'headers'))
    types = gh.Types(hdr, None)
    sizes = {s['name']: s['size']
             for s in json.load(open(os.path.join(HERE, 'structs.json')))['structs']}

    # the ids of include/pod_records.h must be these, in this order
    enum = None
    for lst in hdr.enum_lists:
        names = [en.name for en in lst]
        if names and names[0] == 'REC_' + RECORDS[0][0]:
            enum = names
    want = ['REC_' + r[0] for r in RECORDS] + ['REC_COUNT']
    if enum != want:
        sys.exit('gen_records: enum HostRecordId of include/pod_records.h is %s, not %s'
                 % (enum, want))

    body, table, checks = [], [], []
    for rid, tag, first, end in RECORDS:
        if tag is None:
            size = 2 if rid == 'Word' else 4
            body.append('static const struct HostRecordField fields_%s[] = {' % rid)
            body.append('    { 0, 0, %d, %d, %d, 1 }' % (size, size, KIND_INT))
            body.append('};')
            table.append('    { "%s", %d, %d, 0, fields_%s, 1 }' % (rid, size, size, rid))
            continue
        node = types.tag(('struct', tag))
        if node is None:
            sys.exit('gen_records: no struct %s in include/' % tag)
        t = types.resolve(node)
        if tag in sizes and sizes[tag] != t.size:
            sys.exit('gen_records: struct %s has %d bytes, %d in tools/structs.json'
                     % (tag, t.size, sizes[tag]))
        fl = list(leaves(t, 0, 0, ''))
        # the host layout of the generator (which merges the runs of bytes)
        # must be the one of the compiler
        for _, ho, p, _, _, _, _ in fl:
            checks.append('typedef char check_%d[offsetof(struct %s, %s) == %d ? 1 : -1];'
                          % (len(checks), tag, p, ho))
        checks.append('typedef char check_%d[sizeof(struct %s) == %d ? 1 : -1];'
                      % (len(checks), tag, t.hsize))
        start, stop = 0, t.size
        base = '0'
        if first is not None:
            start = next(o for n, o, _, _ in t.fields if n == first)
            stop = next(o for n, o, _, _ in t.fields if n == end)
            base = 'offsetof(struct %s, %s)' % (tag, first)
            fl = [f for f in fl if start <= f[0] < stop]
        fl = merged(fl)
        hsize = 'sizeof(struct %s)' % tag if first is None else \
            '(offsetof(struct %s, %s) - %s)' % (tag, end, base)
        body.append('static const struct HostRecordField fields_%s[] = {' % rid)
        rows = []
        for o, _, p, s, hs, k, n in fl:
            hexpr = 'offsetof(struct %s, %s)' % (tag, p)
            if base != '0':
                hexpr += ' - ' + base
            rows.append('    { %d, %s, %d, %d, %d, %d }' % (o - start, hexpr, s, hs, k, n))
        body.append(',\n'.join(rows))
        body.append('};')
        table.append('    { "%s", %d, %s, %d, fields_%s, %d }'
                     % (rid, stop - start, hsize, 1 if first is None else 0, rid, len(fl)))

    text = ['/* Generated by tools/gen_records.py from the structures of include/:',
            ' * the records of the game files, Amiga layout <-> host layout',
            ' * (host/records.c).  Do not edit. */',
            '#include <stddef.h>',
            '#include "pod.h"',
            '#include "pod_records.h"', ''] + checks + [''] + body + [
            '', 'const struct HostRecord HostRecordTable[REC_COUNT] = {',
            ',\n'.join(table), '};', '']
    os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
    open(out, 'w').write('\n'.join(text))
    print('gen_records: %d records -> %s' % (len(RECORDS), out))


if __name__ == '__main__':
    main()

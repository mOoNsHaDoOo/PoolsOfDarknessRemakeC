#!/usr/bin/env python3
"""Disassembler of the ECL scripts of Pools of Darkness (ECL.GLB).

The game data is licensed and never part of the repository: point the tool
at the file of your own installation.  Output goes to build/ (ignored).

usage: ecldis.py ECL.GLB [OUTDIR]

Format, as read by the interpreter (RunEcl, EclReadOperands, EclEvalOperand,
EclSkipCommand, EclReadStringOperand, DecodeEclChar):
* ECL.GLB is a GLIB archive (docs/RESOURCES.md); block n is the program of
  area n, loaded at EclCode + $8000, so addresses in the code are $8000 +
  offset in the block.  The program starts with the entry jumps read by
  EclStartArea.
* an instruction is an opcode byte followed by operands; each operand is a
  type byte and a value:
    0     immediate byte          (1 byte)
    1, 3  variable (address)      (2 bytes, low first)
    2     immediate word          (2 bytes, low first)
    $80   string literal: length n, then n bytes of 6-bit characters
          (4 characters every 3 bytes; codes < $20 are letters + $40)
    $81   string variable         (2 bytes)
* variable addresses: 1..$400 GameVars (variable N = GameVars + N, a few
  computed: $10, $11, $23, $2D, $32, $34, $35), $401..$800 fields of the
  current character, $8000..$9DFF the program memory.
* some opcodes read a second group of operands whose count is an earlier
  operand (menus, ON GOTO/GOSUB, TREASURE).
"""
import os, sys, json, struct, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# opcode: (name, fixed operands, index of the operand giving the count of a
# second group, or None) -- from the handlers called by EclDispatch
OPS = {
    0x00: ('EXIT', 0, None), 0x01: ('GOTO', 1, None), 0x02: ('GOSUB', 1, None),
    0x03: ('COMPARE', 2, None), 0x04: ('ADD', 3, None), 0x05: ('SUBTRACT', 3, None),
    0x06: ('DIVIDE', 3, None), 0x07: ('MULTIPLY', 3, None), 0x08: ('RANDOM', 2, None),
    0x09: ('SAVE', 2, None), 0x0A: ('LOAD CHARACTER', 1, None), 0x0B: ('LOAD MONSTER', 3, None),
    0x0C: ('SETUP MONSTER', 4, None), 0x0D: ('APPROACH', 0, None), 0x0E: ('PICTURE', 1, None),
    0x0F: ('INPUT NUMBER', 2, None), 0x10: ('INPUT STRING', 2, None), 0x11: ('PRINT', 1, None),
    0x12: ('PRINTCLEAR', 1, None), 0x13: ('RETURN', 0, None), 0x14: ('COMPARE AND', 4, None),
    0x15: ('VERTICAL MENU', 3, 3), 0x16: ('IF =', 0, None), 0x17: ('IF <>', 0, None),
    0x18: ('IF <', 0, None), 0x19: ('IF >', 0, None), 0x1A: ('IF <=', 0, None),
    0x1B: ('IF >=', 0, None), 0x1C: ('CLEAR MONSTERS', 0, None), 0x1D: ('PARTY STRENGTH', 0, None),
    0x1E: ('CHECK PARTY', 6, None), 0x1F: ('JOURNAL ENTRY', 1, None), 0x20: ('NEW ECL', 1, None),
    0x21: ('LOAD FILES', 2, None), 0x22: ('PARTY SURPRISE', 0, None), 0x23: ('SURPRISE', 0, None),
    0x24: ('COMBAT', 0, None), 0x25: ('ON GOTO', 2, 2), 0x26: ('ON GOSUB', 2, 2),
    0x27: ('TREASURE', 4, 4), 0x28: ('ROB', 3, None), 0x29: ('ENCOUNTER MENU', 0, None),
    0x2A: ('GETTABLE', 3, None), 0x2B: ('HORIZONTAL MENU', 2, 2), 0x2C: ('PARLAY', 1, None),
    0x2D: ('CALL', 1, None), 0x2E: ('DAMAGE', 5, None), 0x2F: ('AND', 3, None),
    0x30: ('OR', 3, None), 0x31: ('HORIZONTAL MENU 2', 2, 2), 0x32: ('FIND ITEM', 1, None),
    0x33: ('PRINT RETURN', 0, None), 0x34: ('CLOCK', 2, None), 0x35: ('SAVE TABLE', 3, None),
    0x36: ('ADD NPC', 2, None), 0x37: ('LOAD PIECES', 2, None), 0x38: ('PROGRAM', 1, None),
    0x39: ('WHO', 1, None), 0x3A: ('DELAY', 0, None), 0x3B: ('SPELL', 3, None),
    0x3C: ('PROTECTION', 1, None), 0x3D: ('CLEAR BOX', 0, None), 0x3E: ('DUMP', 0, None),
    0x3F: ('FIND SPECIAL', 1, None), 0x40: ('DESTROY ITEMS', 1, None), 0x41: ('ADD EXPERIENCE', 2, None),
}
# operands that the instruction writes (0-based) -- the others are read
WRITES = {'COMPARE': (), 'ADD': (2,), 'SUBTRACT': (2,), 'DIVIDE': (2,), 'MULTIPLY': (2,),
          'RANDOM': (1,), 'SAVE': (1,), 'INPUT NUMBER': (1,), 'INPUT STRING': (1,),
          'GETTABLE': (2,), 'AND': (2,), 'OR': (2,), 'VERTICAL MENU': (0,), 'HORIZONTAL MENU': (0,),
          'HORIZONTAL MENU 2': (0,), 'WHO': (0,)}


def glib_blocks(d):
    assert d[:4] == b'GLIB', 'not a GLIB archive'
    n = struct.unpack('>H', d[8:10])[0]
    offs = [struct.unpack('>I', d[0x10 + 4 * i:0x14 + 4 * i])[0] for i in range(n + 1)]
    return [d[offs[i]:offs[i + 1]] for i in range(n)]


def chars6(raw):
    out, bits, nb = [], 0, 0
    for b in raw:
        bits = (bits << 8) | b; nb += 8
        while nb >= 6:
            nb -= 6
            c = (bits >> nb) & 0x3f
            if c:
                out.append(chr(c + 0x40) if c < 0x20 else chr(c))
    return ''.join(out)


def operands(code, pc, count):
    """decode count operands after pc (pc at the byte before the first one)"""
    res = []
    for _ in range(count):
        t = code[pc + 1]; lo = code[pc + 2]
        if t in (1, 2, 3):
            v = lo | (code[pc + 3] << 8); pc += 3
            res.append(('var' if t != 2 else 'word', v))
        elif t == 0x80:
            s = chars6(code[pc + 3:pc + 3 + lo]); pc += 2 + lo
            res.append(('str', s))
        elif t == 0x81:
            res.append(('strvar', lo | (code[pc + 3] << 8))); pc += 3
        else:
            res.append(('byte', lo)); pc += 2
    return res, pc


def decode_at(code, pc, base):
    op = code[pc]
    if op not in OPS:
        return None
    name, n, cnt = OPS[op]
    start = pc
    ops, pc = operands(code, pc, n)
    if cnt is not None:
        k = ops[cnt - 1][1] if ops[cnt - 1][0] in ('byte', 'word') else 0
        more, pc = operands(code, pc, k)
        ops += more
    return name, ops, pc + 1


def disasm(code, base=0x8000):
    """recursive descent from the start of the program: GOTO, GOSUB,
    ON GOTO/GOSUB targets and fall-through (not after EXIT, GOTO,
    RETURN); bytes never reached are data (tables read by GETTABLE)"""
    # the program starts with the entry jumps read by EclStartArea: each
    # one is a separate entry point
    seen, work = {}, [0, 4, 8, 12, 16]
    while work:
        pc = work.pop()
        while 0 <= pc < len(code) and pc not in seen:
            try:
                r = decode_at(code, pc, base)
            except IndexError:
                r = None
            if r is None:
                break
            name, ops, nxt = r
            seen[pc] = (base + pc, name, ops)
            if name in ('GOTO', 'GOSUB', 'ON GOTO', 'ON GOSUB'):
                for o in (ops if name in ('GOTO', 'GOSUB') else ops[2:]):
                    if o[0] == 'var' and base <= o[1] < base + len(code):
                        work.append(o[1] - base)
            if name.startswith('IF '):
                # the next command runs only if the condition holds: the
                # one after it is reachable too
                try:
                    r2 = decode_at(code, nxt, base)
                    if r2:
                        work.append(r2[2])
                except IndexError:
                    pass
            if name in ('EXIT', 'GOTO', 'RETURN'):
                break
            pc = nxt
    out = []
    covered = set()
    for pc in sorted(seen):
        out.append(seen[pc])
    return out


def disasm_linear(code, base=0x8000):
    pc, out = 0, []
    while pc < len(code):
        op = code[pc]
        if op not in OPS:
            out.append((base + pc, '?? %02X' % op, [])); pc += 1
            continue
        name, n, cnt = OPS[op]
        start = pc
        try:
            ops, pc = operands(code, pc, n)
            if cnt is not None:
                k = ops[cnt - 1][1] if ops[cnt - 1][0] in ('byte', 'word') else 0
                more, pc = operands(code, pc, k)
                ops += more
        except IndexError:
            out.append((base + start, name + ' (truncated)', [])); break
        pc += 1
        out.append((base + start, name, ops))
        if name == 'EXIT' and not out[:-1]:
            pass
    return out


def fmt(o, gv):
    k, v = o
    if k == 'var':
        if 1 <= v <= 0x400:
            return gv.get(v, 'V%03X' % v)
        if 0x401 <= v <= 0x800:
            return 'CHAR+%03X' % (v - 0x400)
        return '[%04X]' % v
    if k == 'str':
        return '"%s"' % v
    if k == 'strvar':
        return 'S[%04X]' % v
    return ('#%d' % v) if k == 'byte' else ('#$%X' % v)


def main():
    src = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'build/ecl')
    os.makedirs(outdir, exist_ok=True)
    spec = json.load(open(os.path.join(ROOT, 'tools/structs.json')))
    gv = {f[0]: f[3] for s in spec['structs'] if s['name'] == 'GameVars' for f in s['fields']}
    blocks = glib_blocks(open(src, 'rb').read())
    usage = collections.defaultdict(lambda: {'r': 0, 'w': 0, 'areas': set(), 'ctx': []})
    for i, b in enumerate(blocks):
        L = disasm(b)
        lines = []
        last_str = ''
        for k, (a, name, ops) in enumerate(L):
            lines.append('%04X  %-16s %s' % (a, name, ', '.join(fmt(o, gv) for o in ops)))
            strs = [o[1] for o in ops if o[0] == 'str']
            if strs:
                last_str = strs[-1][:60]
            for j, o in enumerate(ops):
                # the operand of CALL is the number of a native routine, the
                # first one of GETTABLE/SAVE TABLE the base of a table
                if name == 'CALL' or (name == 'GETTABLE' and j == 0) or (name == 'SAVE TABLE' and j == 1):
                    continue
                if o[0] == 'var' and 1 <= o[1] <= 0x400:
                    u = usage[o[1]]
                    u['w' if j in WRITES.get(name, ()) else 'r'] += 1
                    u['areas'].add(i)
                    if len(u['ctx']) < 4:
                        nxt = [x[1] for x2 in L[k + 1:k + 4] for x in x2[2] if x[0] == 'str']
                        u['ctx'].append('%d:%04X %s %s | %s' % (i, a, name, ', '.join(fmt(x, gv) for x in ops),
                                                               (nxt[0] if nxt else last_str)[:50]))
        open(os.path.join(outdir, 'area%02d.txt' % i), 'w').write('\n'.join(lines) + '\n')
    rep = []
    for v in sorted(usage):
        u = usage[v]
        rep.append('V%03X %-22s r=%-3d w=%-3d areas=%d\n    %s' % (v, gv.get(v, ''), u['r'], u['w'], len(u['areas']),
                                                           '\n    '.join(u['ctx'])))
    open(os.path.join(outdir, 'variables.txt'), 'w').write('\n'.join(rep) + '\n')
    print('blocks', len(blocks), 'variables used', len(usage), '->', outdir)


if __name__ == '__main__':
    main()

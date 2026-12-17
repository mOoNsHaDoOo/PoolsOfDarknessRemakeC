#!/usr/bin/env python3
"""What the original program never uses.

Reads the original executable (orig/pod.exe) with the disassembler
(tools/disasm.py) and lists, by name (tools/names.json):

  * the functions nothing calls, jumps to or points to (a pointer in a
    table, an ALV thunk, a callback);
  * the named variables of the DATA hunk nothing reads or writes (no A4
    relative access, no absolute reference, no pointer to them, no access
    that starts at an earlier named object and runs into them);
  * the pointers of the DATA hunk to data in the code hunk (texts) that are
    not part of a named table and that nothing accesses: texts the program
    carries but never shows.

Only the original binary is looked at, so the lists say what the game
itself never uses, whatever the C does.  Writes docs/UNUSED.md (names and
addresses only: no game texts).

    python3 -I tools/unused.py [orig/pod.exe] [docs/UNUSED.md]
"""
import sys, os, json, bisect, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import disasm                                         # noqa: E402
from disasm import A4BASE                              # noqa: E402


def main():
    exe = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'orig/pod.exe')
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'docs/UNUSED.md')
    p = disasm.analyse(exe)
    names = {int(k, 16): v for k, v in json.load(open(os.path.join(ROOT, 'tools/names.json'))).items()}

    # every reference: target -> set of referencing addresses
    refs = collections.defaultdict(set)
    for a, ins in p.insn.items():
        for i, k, t in p.op_refs(ins):
            refs[t].add(a)
    for r in p.reloc:                    # absolute addresses and pointers
        refs[p.l(r)].add(r)
    for thunk, f in p.alv.items():       # an ALV thunk counts once it is used
        if refs.get(thunk):
            refs[f].add(thunk)

    def fn(a):
        return p.fn_of.get(p.owner.get(a, a))

    # functions whose real entry is a few bytes before (see difftest.py
    # TRUE_ENTRY: their first pushes lie at the end of the previous module)
    for f, entry in ((0x420f8, 0x420f2), (0x42f42, 0x42f3c)):
        refs[f] |= refs.get(entry, set())

    # functions
    funcs = sorted(f for f in p.funcs if f in p.insn)
    unused_funcs = []
    ends = {a + ins.size: ins for a, ins in p.insn.items()}
    for f in funcs:
        if any(fn(x) != f for x in refs.get(f, ())):
            continue
        before = ends.get(f)             # reached by falling into it
        if before is not None and not before.mnemonic.startswith(('rts', 'jmp', 'bra', 'rte', 'rtr')):
            continue
        unused_funcs.append(f)

    # how each reference reaches its target: "open" when the code takes the
    # address (lea, pea, an immediate, a pointer in the data) or reads with
    # an index register, so it may walk past the object into the next ones
    from disasm import INDEXED
    import capstone.m68k as M
    open_refs = set()
    for a, ins in p.insn.items():
        lea = ins.mnemonic.startswith(('lea', 'pea'))
        for i, k, t in p.op_refs(ins):
            op = ins.operands[i]
            if lea or (op.type == M.M68K_OP_MEM and op.address_mode in INDEXED):
                open_refs.add(t)
    for r in p.reloc:
        t = p.l(r)
        if p.in_data(r):
            open_refs.add(t)
        else:
            ins = p.insn.get(p.owner.get(r, r))
            if ins is None or ins.mnemonic.startswith(('lea', 'pea')) or '#' in ins.op_str:
                open_refs.add(t)

    # named data objects: [a, next named address).  An object is used when
    # something refers into it, or when it lies after an object reached
    # "openly" with nothing referring directly in between (a table read
    # with an index from its start reaches its later rows)
    data = sorted(a for a in names if p.in_data(a))
    direct = collections.defaultdict(lambda: [False, False])    # touched, open
    for t in refs:
        if not p.in_data(t):
            continue
        i = bisect.bisect_right(data, t) - 1
        if i >= 0:
            direct[data[i]][0] = True
            if t in open_refs:
                direct[data[i]][1] = True
    used, walk = set(), set()
    walking = False
    for a in data:
        touched, opened = direct[a] if a in direct else (False, False)
        if touched:
            used.add(a)
            walking = opened
        elif walking:
            used.add(a)
        if walking:
            walk.add(a)          # its later bytes may be reached by an index
    unused_data = [a for a in data if a not in used and a not in p.alv]

    import glob, re
    arrays = set()
    for f in glob.glob(os.path.join(ROOT, 'src', '*.c')) + glob.glob(os.path.join(ROOT, 'include', '*.h')):
        for m in re.finditer(r'^extern\b[^;(]*?\b(\w+)\s*\[[^\]]*\]\s*;', open(f, encoding='latin-1').read(), re.M):
            arrays.add(m.group(1))
    tables = [a for a in data if names[a] in arrays and a in p.reloc]

    # pointers to the code hunk nobody reads
    dead_ptrs = []
    for r in sorted(p.reloc):
        if not p.in_data(r) or not p.in_code(p.l(r)) or p.l(r) in p.insn:
            continue
        if r - 2 in p.alv or refs.get(r):
            continue
        i = bisect.bisect_right(data, r) - 1
        if i >= 0 and data[i] == r:
            continue                     # a named pointer: listed above if unused
        if i >= 0 and data[i] in walk:
            continue                     # inside a table read with an index
        # a slot of a table of pointers the C declares as an array, read
        # with an index from its start: every name between the start and the
        # slot is a pointer slot of the same table
        j = bisect.bisect_right(tables, r) - 1
        if j >= 0 and tables[j] in used and \
                all(x in p.reloc for x in data if tables[j] <= x <= r):
            continue
        dead_ptrs.append(r)

    def nm(a):
        return names.get(a, '$%05X' % a)

    L = ['# Cose che il gioco originale non usa',
         '',
         'Generato da `tools/unused.py` sul solo eseguibile originale: elenca ciò',
         "a cui nessuna istruzione, nessun puntatore e nessuna tabella dell'originale",
         'fa riferimento. Sono resti di altre versioni o di altri giochi della serie',
         '(lo stesso motore), oppure codice e dati preparati e mai collegati. Il C li',
         'ricostruisce lo stesso, perché il programma deve restare identico.',
         '',
         '## Funzioni mai chiamate (%d)' % len(unused_funcs),
         '',
         'Nessuna chiamata, salto o puntatore le raggiunge (le funzioni vuote',
         '`*Stub`/`*Nop` sono quasi tutte qui).',
         '']
    for f in unused_funcs:
        L.append('* `%s` ($%05X)' % (nm(f), f))
    L += ['',
          '## Variabili con un nome mai lette né scritte (%d)' % len(unused_data),
          '',
          "Nessun accesso le raggiunge, nemmeno un accesso con indice partito da un",
          "oggetto precedente (il conto è prudente: un oggetto che segue una tabella",
          "letta con un indice conta come usato).",
          '']
    for a in unused_data:
        L.append('* `%s` ($%05X)' % (nm(a), a))
    L += ['',
          '## Puntatori a testi mai usati (%d)' % len(dead_ptrs),
          '',
          "Puntatori del DATA che non fanno parte di una tabella in uso e che nessuna",
          "istruzione legge: i testi a cui puntano (nell'hunk di codice) il gioco non",
          "li mostra mai. Indirizzo del puntatore → indirizzo del testo.",
          '']
    for r in dead_ptrs:
        L.append('* $%05X → $%05X (dopo `%s`)' % (r, p.l(r), nm(data[bisect.bisect_right(data, r) - 1])))
    open(out, 'w').write('\n'.join(L) + '\n')
    print('functions', len(unused_funcs), 'data', len(unused_data), 'text pointers', len(dead_ptrs), '->', out)


if __name__ == '__main__':
    main()

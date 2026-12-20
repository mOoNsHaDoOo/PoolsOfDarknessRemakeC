#!/usr/bin/env python3
"""Report the extern declarations of global variables in the hand-written C.

usage: globals.py [--conflicts | --dups | --json FILE] [NAME...]

Every `extern` line of src/*.c and include/*.h that declares objects (not
functions) is split into its declarators; the type of each object is
normalised (qualifiers `const`, `volatile`, `__far`, `__chip` dropped,
array sizes compared apart (declarations with
different explicit sizes are a conflict too), `Player` = `struct Player`, ...) so that two
declarations of the same object can be compared.

  --conflicts   objects declared with different types (default)
  --dups        objects declared more than once
  --json FILE   everything, as JSON (name -> list of declarations)
"""
import glob, json, os, re, sys, collections

SIZES = {}                              # (name, declarator) -> array sizes
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

TYPEDEFS = {'Player': 'struct Player', 'Item': 'struct Item', 'ItemType': 'struct ItemType',
            'UBYTE': 'uint8_t', 'BYTE': 'int8_t', 'UWORD': 'uint16_t', 'WORD': 'int16_t',
            'ULONG': 'uint32_t', 'LONG': 'int32_t', 'APTR': 'void *', 'char': 'char'}


def split_top(s, sep=','):
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch in '([{':
            depth += 1
        elif ch in ')]}':
            depth -= 1
        if ch == sep and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    out.append(cur)
    return out


def parse_line(line):
    """[(name, normalised type, declarator)] for one extern line, or []"""
    code = re.sub(r'/\*.*?\*/', '', line)
    code = re.sub(r'/\*.*$', '', code).strip()      # a comment going on below
    m = re.match(r'extern\s+(.*);$', code)
    if not m:
        return []
    body = m.group(1)
    words = []
    rest = body
    # the base type: words up to the first declarator
    m = re.match(r'((?:(?:const|volatile|unsigned|signed|__far|__chip|__near)\s+)*'
                 r'(?:(?:struct|union|enum)\s+\w+|\w+)(?:\s+(?:const|volatile|__far|__chip|__near))*)\s*(.*)$', body)
    if not m:
        return []
    base, decls = m.group(1), m.group(2)
    base = ' '.join(w for w in base.split() if w not in ('const', 'volatile', '__far', '__chip', '__near'))
    base = TYPEDEFS.get(base, base)
    out = []
    for d in split_top(decls):
        d = d.strip()
        if not d:
            continue
        fp = re.match(r'\(\s*(\**)\s*(\w+)\s*(\[[^\]]*\])?\s*\)\s*\((.*)\)$', d)
        if fp:                                  # pointer to function
            out.append((fp.group(2), '%s (%s%s)(%s)' % (base, fp.group(1), '[]' if fp.group(3) else '',
                                                       re.sub(r'\s+', ' ', fp.group(4))), d))
            continue
        if '(' in d:                            # a function, not an object
            return []
        dm = re.match(r'((?:\*\s*(?:const\s+|__far\s+)?)*)(\w+)\s*((?:\[[^\]]*\])*)$', d)
        if not dm:
            continue
        ptr = dm.group(1).count('*')
        dims = len(re.findall(r'\[', dm.group(3)))
        t = base
        if t.endswith('*'):
            t = t[:-1].strip()
            ptr += 1
        out.append((dm.group(2), t + ' ' + '*' * ptr + '[]' * dims, d))
        SIZES[dm.group(2), d] = re.sub(r'\s+', '', dm.group(3))
    return out


def collect():
    decl = collections.defaultdict(list)
    for p in sorted(glob.glob(os.path.join(ROOT, 'src/*.c')) + glob.glob(os.path.join(ROOT, 'include/*.h'))):
        rel = os.path.relpath(p, ROOT)
        lines = open(p, encoding='latin-1').read().split('\n')
        for i, line in enumerate(lines, 1):
            if not line.lstrip().startswith('extern'):
                continue
            # a declaration wrapped over several lines: join them up to the ;
            j = i
            while ';' not in re.sub(r'/\*.*?\*/|/\*.*$', '', line) and j < len(lines):
                line = line.rstrip() + ' ' + lines[j].strip()
                j += 1
            for name, t, d in parse_line(line.strip()):
                decl[name].append({'file': rel, 'line': i, 'type': t.strip(), 'text': line.strip(),
                                   'sizes': SIZES.get((name, d), '')})
    return decl


def main():
    args = sys.argv[1:]
    mode = '--conflicts'
    if args and args[0].startswith('--'):
        mode = args.pop(0)
    decl = collect()
    if mode == '--json':
        json.dump(decl, open(args.pop(0), 'w'), indent=1)
        return
    names = args or sorted(decl)
    n = 0
    for name in names:
        v = decl.get(name, [])
        types = {x['type'] for x in v}
        sizes = {x['sizes'] for x in v if x['sizes'] and '[]' not in x['sizes']}
        if len(sizes) > 1:                      # the same array with different sizes
            types |= sizes
        if (mode == '--conflicts' and len(types) > 1) or (mode == '--dups' and len(v) > 1) or args:
            n += 1
            print('## %s  (%s)' % (name, ' | '.join(sorted(types))))
            for x in v:
                print('    %s:%d  %s' % (x['file'], x['line'], x['text'][:140]))
    print('%d objects, %d declarations; %d listed' % (len(decl), sum(map(len, decl.values())), n), file=sys.stderr)


if __name__ == '__main__':
    main()

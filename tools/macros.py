#!/usr/bin/env python3
"""Report the #define macros of the hand-written C defined in more than one place.

usage: macros.py [--conflicts | --dups | --json FILE] [NAME...]

Every `#define` of src/*.c and include/*.h is collected with its value
(comments and blanks dropped; numbers compared by value, so 0x10 and 16
are the same).  A macro should have one definition: in the header of its
module, in a shared header (include/pod_game.h, pod_keys.h, ...) when
several modules use it, or in the .c file that alone uses it.

  --dups        macros defined more than once (default)
  --conflicts   only those whose definitions differ
  --json FILE   everything, as JSON (name -> list of definitions)

Include guards (NAME_H) are not listed.  Definitions in different branches
of the same #if/#ifdef (#else, #elif) are alternatives, as the host build
(POD_HOST, docs/PORTING.md) has for some: one of them only is a definition.
"""
import glob, json, os, re, sys, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFINE = re.compile(r'^\s*#\s*define\s+(\w+)(\([^)]*\))?(.*)$')


def logical_lines(path):
    """(line number, text) with backslash continuations joined"""
    lines = open(path, encoding='latin-1').read().split('\n')
    i = 0
    while i < len(lines):
        start, text = i + 1, lines[i]
        while text.endswith('\\') and i + 1 < len(lines):
            i += 1
            text = text[:-1] + ' ' + lines[i]
        yield start, text
        i += 1


def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', ' ', s)
    return s.split('/*')[0]


def norm_number(tok):
    try:
        v = int(tok.rstrip('uUlL'), 0)
        return str(v)
    except ValueError:
        return tok


ESCAPES = {'n': 10, 'r': 13, 't': 9, '0': 0, '\\': 92, "'": 39, 'b': 8, 'e': 27}


def char_value(tok):
    """'a' -> 97, '\\r' -> 13; other tokens unchanged"""
    m = re.match(r"^'(\\?)(.)'$", tok)
    if not m:
        return tok
    return str(ESCAPES.get(m.group(2), ord(m.group(2))) if m.group(1) else ord(m.group(2)))


def balanced(toks):
    depth = 0
    for t in toks:
        depth += (t == '(') - (t == ')')
        if depth < 0:
            return False
    return depth == 0


def normalise(params, value):
    v = strip_comments(value).strip()
    toks = re.findall(r"0[xX][0-9a-fA-F]+[uUlL]*|\d+[uUlL]*|\w+|'(?:\\.|[^'])'|\S", v)
    toks = [norm_number(t) if re.match(r'\d|0[xX]', t) else char_value(t) for t in toks]
    # (x) and x are the same value
    while len(toks) >= 3 and toks[0] == '(' and toks[-1] == ')' and balanced(toks[1:-1]):
        toks = toks[1:-1]
    return (params or '').replace(' ', '') + ' '.join(toks)


CONDITION = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b')


def collect():
    defs = collections.defaultdict(list)
    paths = sorted(glob.glob(os.path.join(ROOT, 'src/*.c')) + glob.glob(os.path.join(ROOT, 'include/*.h')))
    for p in paths:
        rel = os.path.relpath(p, ROOT)
        stack, count = [], 0            # [(conditional id, branch)] of the open #ifs
        for ln, text in logical_lines(p):
            c = CONDITION.match(text)
            if c:
                kind = c.group(1)
                if kind.startswith('if'):
                    count += 1
                    stack.append((rel, count, 0))
                elif kind in ('elif', 'else') and stack:
                    f, n, branch = stack[-1]
                    stack[-1] = (f, n, branch + 1)
                elif kind == 'endif' and stack:
                    stack.pop()
                continue
            m = DEFINE.match(text)
            if not m:
                continue
            name = m.group(1)
            if name.endswith('_H') and not m.group(3).strip():
                continue                        # include guard
            defs[name].append({'file': rel, 'line': ln, 'value': normalise(m.group(2), m.group(3)),
                               'text': text.strip(), 'branches': list(stack)})
    return defs


def alternatives(a, b):
    """Two definitions in different branches of the same conditional."""
    branch = {(f, n): k for f, n, k in a['branches']}
    return any((f, n) in branch and branch[f, n] != k for f, n, k in b['branches'])


def definitions(v):
    """The definitions that are not alternatives of an earlier one."""
    out = []
    for d in v:
        if not any(alternatives(d, e) for e in out):
            out.append(d)
    return out


def main():
    args = sys.argv[1:]
    mode = '--dups'
    if args and args[0].startswith('--'):
        mode = args.pop(0)
    defs = collect()
    if mode == '--json':
        json.dump(defs, open(args.pop(0), 'w'), indent=1)
        return
    n = 0
    for name in args or sorted(defs):
        v = defs.get(name, [])
        real = definitions(v)
        values = {d['value'] for d in real}
        if (mode == '--dups' and len(real) > 1) or (mode == '--conflicts' and len(values) > 1) \
                or args:
            n += 1
            print('## %s%s' % (name, '  (DIFFERENT VALUES)' if len(values) > 1 else ''))
            for d in v:
                print('    %s:%d  %s' % (d['file'], d['line'], d['text'][:120]))
    print('%d macros, %d definitions; %d listed' % (len(defs), sum(map(len, defs.values())), n),
          file=sys.stderr)


if __name__ == '__main__':
    main()

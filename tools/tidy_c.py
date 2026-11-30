#!/usr/bin/env python3
"""Readability clean-ups of the generated C that do not change its meaning.

Applied by tools/ghidra2c.py to every converted function:

* local variables that Ghidra declares but the body never uses are
  removed (some are huge arrays made up from stray stack offsets, e.g.
  acStackY_1804b[98325]: they only waste stack in the SAS/C build);
* character constants Ghidra prints for small numbers ('\\x03', '\\a')
  become numbers; only values 0..0x7F, whose value does not depend on
  char being signed; '\\0', '\\t', '\\n', '\\r' and printable characters stay;
* effect numbers in the calls of the effect functions become EF_
  constants (effect_constants, with the table from tools/structs.json);
* string constants of the original (LAB_/DAT_ addresses) get their text
  as a comment (string_comments, called with the memory image);
* `x = x + n;` / `x = x - n;` statements become `x += n;` / `x -= n;`, and
  `x = x + 1` / `x = x + -1` in a statement or in the step of a for loop
  become `x++` / `x--` (the value of the expression is not used there).

Usage as a script: tidy_c.py file.c ... (prints the result, for tests).
"""
import re, sys

_ESC = {'a': 7, 'b': 8, 'v': 11, 'f': 12}


def _charnum(m):
    s = m.group(1)
    if s.startswith('x'):
        v = int(s[1:], 16)
        if v >= 0x80:
            return m.group(0)
        return str(v) if v < 10 else '0x%x' % v
    return str(_ESC[s])


def char_constants(c):
    # outside string literals only: split on "..." tokens
    parts = re.split(r'("(?:[^"\\\n]|\\.)*")', c)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r"'\\(x[0-9a-fA-F]{2}|[abvf])'", _charnum, parts[i])
    return ''.join(parts)


# a simple operand: identifier, member access, number, char constant,
# optionally behind casts; nothing with lower precedence than + and -
_OPND = r"(?:\((?:\w+ ?\**)\))*(?:[\w.]+(?:->\w+)*|'(?:[^'\\]|\\.+?)')"


def compound_assign(c):
    def stmt(m):
        ind, lhs, op, rhs = m.group(1), m.group(2), m.group(3), m.group(4)
        if op == '+' and rhs in ('1', '-1'):
            return '%s%s%s;' % (ind, lhs, '++' if rhs == '1' else '--')
        if op == '-' and rhs == '1':
            return '%s%s--;' % (ind, lhs)
        return '%s%s %s= %s;' % (ind, lhs, op, rhs)
    lhs = r'(\w+(?:->\w+|\.\w+)*)'
    c = re.sub(r'^(\s*)%s = \2 ([+-]) (%s);$' % (lhs, _OPND), stmt, c, flags=re.M)
    # step of a for loop: for (...; ...; x = x + 1) {
    c = re.sub(r'(\bfor \([^;\n]*;[^;\n]*; )(\w+) = \2 \+ (-?1)\)',
               lambda m: '%s%s%s)' % (m.group(1), m.group(2), '++' if m.group(3) == '1' else '--'), c)
    return c


_DECL = re.compile(r'^  (?:volatile )?(?:unsigned )?[A-Za-z_]\w*(?: \w+)?[ *]+(\w+)(?: ?\[\d+\])?;[^\n]*\n', re.M)


_KEYWORDS = {'return', 'goto', 'break', 'continue', 'do', 'else', 'case', 'default'}


def unused_locals(c):
    """drop the declarations of the locals never used in the function"""
    b = c.find('{')
    if b < 0:
        return c
    m = re.compile(r'\n[ \t]*\n').search(c, b)    # Ghidra: declarations, then a blank line
    if not m:
        return c
    e = m.start()
    head, decls, body = c[:b + 1], c[b + 1:e + 1], c[e + 1:]
    lines = decls.splitlines(True)
    # only a block made of declarations alone: a function without locals
    # has no such block, and its first statements must not be taken for one
    if not lines or not all(_DECL.match(l) and l.split()[0] not in _KEYWORDS
                            for l in lines if l.strip()):
        return c
    keep = []
    for line in lines:
        m = _DECL.match(line)
        if m and not re.search(r'\b%s\b' % re.escape(m.group(1)), body):
            continue
        keep.append(line)
    return head + ''.join(keep) + body


def string_text(mem, a):
    """the text at address a when it is a printable NUL-terminated string"""
    b = mem(a, 81)
    if 0 not in b:
        return None
    b = b[:b.index(0)]
    if len(b) < 1 or any(x < 0x20 and x not in (9, 10) or x > 0x7e for x in b):
        return None
    t = b.decode('latin-1').replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t')
    return t.replace('*/', '*\\/')


def string_comments(c, mem):
    """annotate the string constants of the original (LAB_xxxxx in the CODE
    hunk, DAT_xxxxx in the DATA hunk) with their text"""
    def rep(m):
        t = string_text(mem, int(m.group(2), 16))
        # in the DATA hunk only real texts: a byte variable can look like a
        # one-character string
        if t is not None and m.group(1).startswith('DAT') and len(t) < 3:
            t = None
        return m.group(0) if t is None else '%s /* "%s" */' % (m.group(0), t)
    return re.sub(r'(?<![\w"])(?:\(LONG\))?&?((?:LAB|DAT)_0*([0-9a-f]{5}))\b(?!\s*[\[=;]|\s*/\*)', rep, c)


EFFECT_CALLS = ('AddEffect', 'FindEffect', 'RemoveEffect', 'CureEffect', 'ApplySpellEffect',
                'EffectEventCheck')


def effect_constants(c, efnames):
    """second argument of the effect functions: the effect number becomes its
    EF_ constant (names from the game's own table of effect names)"""
    out, i = [], 0
    rx = re.compile(r'\b(%s)\(' % '|'.join(EFFECT_CALLS))
    while True:
        m = rx.search(c, i)
        if not m:
            out.append(c[i:])
            return ''.join(out)
        j, depth = m.end(), 0
        while j < len(c) and not (depth == 0 and c[j] in ',)'):
            depth += {'(': 1, ')': -1}.get(c[j], 0)
            j += 1
        out.append(c[i:j])
        i = j
        if j < len(c) and c[j] == ',':
            a = re.match(r',(\s*)(?:\(\w+\))?(0x[0-9a-fA-F]+|\d+)(?=\s*[,)])', c[j:])
            if a:
                v = int(a.group(2), 0)
                if v in efnames:
                    out.append(',%s%s' % (a.group(1), efnames[v]))
                    i = j + a.end()


def tidy(c):
    c = unused_locals(c)
    c = char_constants(c)
    c = compound_assign(c)
    return c


if __name__ == '__main__':
    for f in sys.argv[1:]:
        sys.stdout.write(tidy(open(f).read()))

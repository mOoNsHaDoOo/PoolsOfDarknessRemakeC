#!/usr/bin/env python3
"""tools/gen_hostdata.py: the DATA hunk of the original program as C, for
the host build (docs/PORTING.md, phase 1).

    python3 tools/gen_hostdata.py orig/pod.exe build/host/hostdata.c

Every object the C sources declare `extern' and that the original keeps
in its DATA or BSS hunk, or as data in its code hunk (the texts of the
modules), is defined with its C type and the initial value of the
original executable: the numbers converted from big-endian, the pointers
(the longwords the hunk relocates) as addresses of the right symbols.
The types come from the sources themselves (read with pycparser after the
preprocessor, with the minimal system headers of tools/hostgen_inc/); the
names and addresses from tools/names.json.  The layout of the original
(SAS/C, 68000: int of 16 bits, pointers of 4 bytes, everything but chars
aligned to a word) is used to read the bytes, the C compiler of the host
lays out the definitions.

All the objects are defined in one file, in the order of their addresses
(the game reads past the end of some tables into the next one), with the
headers of include/ and, for the types declared inside a source file, a
copy of their definition.  The output is generated from the game's
executable and contains its texts: it goes to build/host/ and is never
committed.
"""
import bisect
import copy
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import hunkfile                                   # noqa: E402

from pycparser import c_ast, c_parser, c_generator   # noqa: E402

CPP = ['gcc', '-E', '-std=c89', '-DPOD_HOST', '-DPOD_HOSTGEN', '-nostdinc',
       '-I' + os.path.join(HERE, 'hostgen_inc'), '-include',
       os.path.join(ROOT, 'host', 'sasc_host.h'), '-I' + os.path.join(ROOT, 'include')]

# headers that are not part of the game interface (host only)
SKIP_HEADERS = set()


def warn(msg):
    print('gen_hostdata: ' + msg, file=sys.stderr)


# ---------------------------------------------------------------- parsing

def preprocess(text, name):
    r = subprocess.run(CPP + ['-x', 'c', '-'], input=text, capture_output=True, text=True,
                       cwd=ROOT)
    if r.returncode:
        sys.exit('gen_hostdata: preprocessor failed on %s:\n%s' % (name, r.stderr))
    return r.stdout


def own_lines(pp, path):
    """The lines of the preprocessed text that come from `path' itself."""
    out, mine = [], False
    for line in pp.split('\n'):
        m = re.match(r'# (\d+) "([^"]*)"', line)
        if m:
            mine = os.path.normpath(m.group(2)) == os.path.normpath(path)
            continue
        if mine:
            out.append(line)
    return '\n'.join(out)


class Unit:
    """The declarations of one translation unit (or of all the headers)."""

    def __init__(self, name, ast):
        self.name = name
        self.typedefs = {}       # name -> c_ast type
        self.tags = {}           # ('struct'|'union', tag) -> c_ast.Struct/Union with decls
        self.externs = {}        # object name -> c_ast.Decl
        self.defined = set()     # objects defined here (not extern)
        self.functions = set()   # functions declared or defined
        self.ast = ast
        self.tag_nodes = []      # (key, node) in order of appearance
        self.enums = {}          # enumerator -> c_ast value expression (None: previous + 1)
        self.enum_lists = []
        for ext in ast.ext:
            self.scan(ext)

    def scan_tags(self, node):
        """Struct/union definitions anywhere inside a declaration."""
        if isinstance(node, c_ast.Enum) and node.values is not None:
            self.enum_lists.append(node.values.enumerators)
        if isinstance(node, (c_ast.Struct, c_ast.Union)) and node.decls is not None \
                and node.name:
            key = ('struct' if isinstance(node, c_ast.Struct) else 'union', node.name)
            self.tags[key] = node
            self.tag_nodes.append((key, node))
        for _, child in node.children():
            self.scan_tags(child)

    def scan(self, ext):
        if isinstance(ext, c_ast.FuncDef):
            self.functions.add(ext.decl.name)
            return
        if isinstance(ext, c_ast.Typedef):
            self.scan_tags(ext.type)
            self.typedefs[ext.name] = ext.type
            return
        if not isinstance(ext, c_ast.Decl):
            return
        self.scan_tags(ext.type)
        if ext.name is None:
            return
        if isinstance(ext.type, c_ast.FuncDecl):
            self.functions.add(ext.name)
            return
        if 'static' in ext.storage:
            return
        if 'extern' in ext.storage and ext.init is None:
            self.externs[ext.name] = ext
        else:
            self.defined.add(ext.name)


def parse(text, name, typedef_names=()):
    prefix = ''.join('typedef int %s;\n' % t for t in typedef_names)
    try:
        ast = c_parser.CParser().parse(prefix + text, name)
    except Exception as e:                                  # noqa: BLE001
        sys.exit('gen_hostdata: cannot parse %s: %s' % (name, e))
    if typedef_names:
        ast.ext = ast.ext[len(typedef_names):]
    return ast


def parse_source(f, tnames):
    path = os.path.join('src', f)
    pp = preprocess(open(os.path.join(ROOT, path)).read(), path)
    # the preprocessor reads the file from stdin: its own lines are "<stdin>"
    return Unit(path, parse(own_lines(pp, '<stdin>'), path, tnames))


def read_sources():
    headers = sorted(f for f in os.listdir(os.path.join(ROOT, 'include'))
                     if f.endswith('.h') and f not in SKIP_HEADERS)
    all_h = ('#include <stdarg.h>\n#include <stddef.h>\n#include "pod.h"\n'
             + ''.join('#include "%s"\n' % h for h in headers))
    hdr = Unit('include/*.h', parse(preprocess(all_h, 'headers'), 'headers'))
    tnames = sorted(hdr.typedefs)
    srcs = sorted(f for f in os.listdir(os.path.join(ROOT, 'src')) if f.endswith('.c'))
    with ProcessPoolExecutor(os.cpu_count() or 4) as ex:
        units = list(ex.map(parse_source, srcs, [tnames] * len(srcs)))
    return headers, hdr, units


# ------------------------------------------------------------------ types

# sizes of the original (SAS/C with SHORTINTEGERS, 68000) and of the host
# (x86-64, LP64)
INT_SIZES = {'char': (1, 1), 'short': (2, 2), 'int': (2, 4), 'long': (4, 8)}
STD_INTS = {'int8_t': (1, 1, True), 'uint8_t': (1, 1, False), 'int16_t': (2, 2, True),
            'uint16_t': (2, 2, False), 'int32_t': (4, 4, True), 'uint32_t': (4, 4, False),
            'intptr_t': (4, 8, True), 'uintptr_t': (4, 8, False), 'size_t': (4, 8, False),
            'ptrdiff_t': (4, 8, True)}


def align_up(n, a):
    return (n + a - 1) // a * a


class T:
    """A type: kind 'int', 'ptr', 'array', 'struct', 'union', 'func', 'void';
    size and align in the original, hsize and halign on the host."""

    def __init__(self, kind, size, align, hsize, halign, **kw):
        self.kind, self.size, self.align, self.hsize, self.halign = \
            kind, size, align, hsize, halign
        self.__dict__.update(kw)


def int_type(size, hsize, signed):
    return T('int', size, 1 if size == 1 else 2, hsize, hsize, signed=signed)


def array_type(elem, count):
    size = None if count is None else elem.size * count
    hsize = None if count is None else elem.hsize * count
    return T('array', size, elem.align, hsize, elem.halign, elem=elem, count=count)


class Types:
    def __init__(self, hdr, unit):
        self.hdr, self.unit = hdr, unit
        self.cache = {}

    def typedef(self, name):
        if self.unit is not None and name in self.unit.typedefs:
            return self.unit.typedefs[name]
        return self.hdr.typedefs.get(name)

    def tag(self, key):
        if self.unit is not None and key in self.unit.tags:
            return self.unit.tags[key]
        return self.hdr.tags.get(key)

    def resolve(self, node):
        """c_ast type node -> T"""
        if isinstance(node, c_ast.TypeDecl):
            return self.resolve(node.type)
        if isinstance(node, c_ast.IdentifierType):
            names = node.names
            if len(names) == 1 and names[0] in STD_INTS:
                size, hsize, signed = STD_INTS[names[0]]
                return int_type(size, hsize, signed)
            if len(names) == 1 and self.typedef(names[0]) is not None:
                return self.resolve(self.typedef(names[0]))
            if names == ['void']:
                return T('void', 0, 1, 0, 1)
            if 'float' in names or 'double' in names:
                raise ValueError('floating point type %s' % names)
            size = INT_SIZES['int']
            for n in names:
                if n in INT_SIZES:
                    size = INT_SIZES[n]
            return int_type(size[0], size[1], 'unsigned' not in names)
        if isinstance(node, c_ast.Enum):
            return int_type(2, 4, True)
        if isinstance(node, c_ast.PtrDecl):
            return T('ptr', 4, 2, 8, 8, node=node)
        if isinstance(node, c_ast.ArrayDecl):
            elem = self.resolve(node.type)
            return array_type(elem, None if node.dim is None else self.const(node.dim))
        if isinstance(node, c_ast.FuncDecl):
            return T('func', 0, 2, 0, 1)
        if isinstance(node, (c_ast.Struct, c_ast.Union)):
            kind = 'struct' if isinstance(node, c_ast.Struct) else 'union'
            decls = node.decls
            if decls is None:
                full = self.tag((kind, node.name))
                if full is None:
                    raise ValueError('incomplete %s %s' % (kind, node.name))
                decls = full.decls
            key = id(decls)
            if key in self.cache:
                return self.cache[key]
            fields = []
            off = hoff = size = hsize = 0
            align = halign = 1
            for d in decls:
                if d.bitsize is not None:
                    raise ValueError('bit field in %s %s' % (kind, node.name))
                ft = self.resolve(d.type)
                if kind == 'struct':
                    off = align_up(off, ft.align)
                    hoff = align_up(hoff, ft.halign)
                    fields.append((d.name, off, hoff, ft))
                    off += ft.size
                    hoff += ft.hsize
                    size, hsize = off, hoff
                else:
                    fields.append((d.name, 0, 0, ft))
                    size, hsize = max(size, ft.size), max(hsize, ft.hsize)
                align, halign = max(align, ft.align), max(halign, ft.halign)
            t = T(kind, align_up(size, align), align, align_up(hsize, halign), halign,
                  fields=fields, name=node.name)
            self.cache[key] = t
            return t
        raise ValueError('unknown type node %s' % type(node).__name__)

    def enum_value(self, name):
        for u in (self.unit, self.hdr):
            if u is None:
                continue
            for lst in u.enum_lists:
                v = -1
                for en in lst:
                    v = v + 1 if en.value is None else self.const(en.value)
                    if en.name == name:
                        return v
        raise ValueError('not a constant: %s' % name)

    def const(self, e):
        if isinstance(e, c_ast.ID):
            return self.enum_value(e.name)
        if isinstance(e, c_ast.Constant):
            v = e.value.rstrip('uUlL')
            if e.type == 'char':
                return ord(eval(v))                         # noqa: S307
            return int(v, 0) if not re.match(r'0\d', v) else int(v, 8)
        if isinstance(e, c_ast.BinaryOp):
            a, b = self.const(e.left), self.const(e.right)
            ops = {'+': a + b, '-': a - b, '*': a * b, '<<': a << b if b >= 0 else 0,
                   '>>': a >> b if b >= 0 else 0, '|': a | b, '&': a & b, '^': a ^ b}
            if e.op in ('/', '%'):
                return int(a / b) if e.op == '/' else a - int(a / b) * b
            return ops[e.op]
        if isinstance(e, c_ast.UnaryOp):
            if e.op == 'sizeof':
                raise ValueError('sizeof in an array dimension')
            v = self.const(e.expr)
            return {'-': -v, '+': v, '~': ~v, '!': int(not v)}[e.op]
        if isinstance(e, c_ast.Cast):
            return self.const(e.expr)
        if isinstance(e, c_ast.TernaryOp):
            return self.const(e.iftrue) if self.const(e.cond) else self.const(e.iffalse)
        raise ValueError('not a constant: %s' % type(e).__name__)


# ------------------------------------------------------------- the image

class Image:
    def __init__(self, path):
        hunks = hunkfile.load(path)
        self.hunks = hunks
        self.img, self.relocs = hunkfile.image(hunks)
        self.base = hunkfile.BASES[0]

    def hunk_of(self, addr):
        for h in self.hunks:
            if h.base <= addr < h.end:
                return h
        return None

    def byte(self, addr):
        return self.img[addr - self.base]

    def long(self, addr):
        o = addr - self.base
        return int.from_bytes(self.img[o:o + 4], 'big')

    def initialised(self, addr):
        h = self.hunk_of(addr)
        return h is not None and addr < h.base + len(h.data)


# ----------------------------------------------------------- generation

GEN = c_generator.CGenerator()


class Obj:
    def __init__(self, name, addr, decl=None, unit=None, t=None):
        self.name, self.addr, self.decl, self.unit, self.t = name, addr, decl, unit, t
        self.container = None   # (object, host offset) when it lies inside another
        self.size = None        # bytes of the original
        self.count = None       # dimension given to an array declared without one


class Generator:
    def __init__(self, exe, names_path):
        self.image = Image(exe)
        names = json.load(open(names_path))
        self.addr_names = {}
        for k, v in names.items():
            self.addr_names.setdefault(int(k, 16), v)
        self.name_addr = {v: int(k, 16) for k, v in names.items()}
        self.label_addrs = sorted(self.addr_names)
        self.objs = {}          # name -> Obj
        self.functions = set()
        self.extra_decls = []   # declarations hostdata.c needs
        self.declared = set()   # names visible in hostdata.c (headers)
        self.problems = []
        self.overlays = []      # (inner, container) names

    def problem(self, msg):
        self.problems.append(msg)

    def next_label(self, addr):
        i = bisect.bisect_right(self.label_addrs, addr)
        return self.label_addrs[i] if i < len(self.label_addrs) else self.end_of(addr)

    def end_of(self, addr):
        h = self.image.hunk_of(addr)
        return h.end if h else addr

    def load(self, hdr, units):
        self.declared = set(hdr.externs) | hdr.functions
        for u in [hdr] + units:
            self.functions |= u.functions
        for u in [None] + units:
            src = hdr if u is None else u
            for name, decl in src.externs.items():
                if name in self.objs or name not in self.name_addr:
                    continue        # (not an object of the original: host)
                tys = Types(hdr, u)
                try:
                    t = tys.resolve(decl.type)
                except ValueError as e:
                    self.problem('%s: %s' % (name, e))
                    continue
                self.objs[name] = Obj(name, self.name_addr[name], decl, u, t)

    def text_length(self, addr):
        n = 0
        while self.image.byte(addr + n) != 0 and n < 4096:
            n += 1
        return n + 1

    def sizes(self):
        """The size of each object in the original, and the dimension of the
        arrays declared without one: up to the next object, past the objects
        that lie inside the first element or that are an element of the
        array under another name (the original uses both)."""
        order = sorted(self.objs.values(), key=lambda o: o.addr)
        self.objs_at = {o.addr: o for o in order}
        for i, o in enumerate(order):
            t = o.t
            if t.kind != 'array' or t.count is not None:
                o.size = t.size
                continue
            esize = t.elem.size
            if esize == 1 and o.addr < 0x70000:
                # a text of the code hunk: up to its zero, which may be past
                # the next name (a name for the tail of the text)
                n = self.text_length(o.addr)
                nxt = self.next_label(o.addr)
                if self.addr_names.get(nxt) not in self.functions:
                    n = max(n, nxt - o.addr)
            else:
                end = self.end_of(o.addr)
                for o2 in order[i + 1:]:
                    off = o2.addr - o.addr
                    if off < esize:
                        continue
                    if off % esize == 0 and same_type(o2.t, t.elem):
                        continue
                    end = o2.addr
                    break
                nxt = self.objs_at.get(end)
                if t.elem.kind == 'ptr' and nxt is not None and not holds_pointers(nxt.t) \
                        and end in self.image.relocs:
                    # a table of pointers that goes on into the next object,
                    # which has no pointers (SpellNames into SpellTable[0])
                    self.problem('%s: goes on into %s' % (o.name, nxt.name))
                    while end in self.image.relocs:
                        end += 4
                n, rest = divmod(end - o.addr, esize)
                if rest:
                    self.problem('%s: %d bytes are not whole elements of %d'
                                 % (o.name, end - o.addr, esize))
            o.count = n
            o.t = array_type(t.elem, n)
            o.size = o.t.size

    def overlays_of(self):
        """The objects inside another one: defined as a name for the place
        inside it (the original reads the same bytes through both)."""
        order = sorted(self.objs.values(), key=lambda o: o.addr)
        top = None
        for o in order:
            if top is not None and o.addr < top.addr + top.size:
                hoff = host_offset(top.t, o.addr - top.addr, o.t)
                if hoff is None:
                    self.problem('%s overlaps %s: defined apart' % (o.name, top.name))
                    continue
                o.container = (top, hoff)
                self.overlays.append((o.name, top.name))
                continue
            top = o

    # ---- values

    def type_name(self, ptrnode):
        node = copy.deepcopy(ptrnode)
        n = node
        while n is not None:
            if isinstance(n, c_ast.TypeDecl):
                n.declname = None
            n = getattr(n, 'type', None)
        return GEN.visit(c_ast.Typename(None, [], None, node))

    def target_expr(self, addr):
        """C expression for the address `addr' of the original."""
        h = self.image.hunk_of(addr)
        if h is not None and h.base == 0x70000 and addr < 0x70ca4:
            # the jump table of the far calls: jmp <function>
            return self.target_expr(self.image.long(addr + 2))
        name = self.addr_names.get(addr)
        if name in self.objs:
            return '&' + name
        if name is not None and name in self.functions:
            if name not in self.declared:
                self.extra_decls.append('void %s(void);' % name)
                self.declared.add(name)
            # (through AnyFunction, pod_types.h: the tables hold functions of
            # other prototypes, as the original does)
            return '(AnyFunction)' + name
        for o in self.objs.values():
            if o.addr < addr < o.addr + max(o.size, 1):
                return self.inside(o, addr - o.addr)
        if name is None:
            name = 'HostData_%x' % addr
        # an object no C source names: its bytes
        self.aux(name, addr)
        return '&' + name

    def inside(self, o, off):
        """&o + off (off in bytes of the original) as a C expression."""
        expr, t = o.name, o.t
        while off:
            if t.kind == 'array' and t.elem.size:
                i, off = divmod(off, t.elem.size)
                expr, t = '%s[%d]' % (expr, i), t.elem
            elif t.kind == 'struct':
                for fname, foff, _, ft in reversed(t.fields):
                    if foff <= off:
                        break
                expr, t, off = '%s.%s' % (expr, fname), ft, off - foff
            else:
                break
        if off:
            return '((char *)&%s + %d)' % (expr, off)
        return '&' + expr

    def aux(self, name, addr):
        """An object of the original that no C source declares, pointed to by
        the data: defined as bytes, or pointers when it holds relocations."""
        if name in self.objs:
            return
        span = self.next_label(addr) - addr
        o = Obj(name, addr)
        relocs = [a for a in range(addr, addr + span) if a in self.image.relocs]
        if relocs and span % 4 == 0 and relocs == list(range(addr, addr + span, 4)):
            o.t = array_type(T('ptr', 4, 2, 8, 8, node=None), span // 4)
            o.ctype = 'void *'
        else:
            if relocs:
                self.problem('%s: relocations in an object of bytes' % name)
            if addr < 0x70000:
                span = max(span, self.text_length(addr))
            o.t = array_type(int_type(1, 1, True), span)
            o.ctype = 'char'
        o.size = o.t.size
        self.objs[name] = o
        self.aux_order.append(o)
        self.extra_decls.append('extern %s %s[%d];' % (o.ctype, name, o.t.count))

    def value(self, t, addr):
        if t.kind == 'int':
            if any(a in self.image.relocs for a in range(addr - 3, addr + t.size)):
                # an address of the original, read as a number: it means
                # nothing on the host (a part of an OS structure kept as bytes,
                # an object that overlaps a table of pointers)
                self.reloc_as_number.add(self.current)
                return '0'
            v = int.from_bytes(bytes(self.image.byte(addr + i) for i in range(t.size)), 'big')
            if t.signed and v >= 1 << (8 * t.size - 1):
                v -= 1 << (8 * t.size)
            if t.size == 4 and v == -0x80000000:
                return '(-0x7fffffffL - 1)'
            return str(v) if -10 < v < 10 else ('-0x%x' % -v if v < 0 else '0x%x' % v)
        if t.kind == 'ptr':
            v = self.image.long(addr)
            cast = '(%s)' % (self.type_name(t.node) if t.node is not None else 'void *')
            if addr in self.image.relocs:
                return cast + self.target_expr(v)
            if v == 0:
                return '0'
            self.problem('$%x: pointer of value $%x without relocation' % (addr, v))
            return '%s(intptr_t)0x%x' % (cast, v)
        if t.kind == 'array':
            return '{' + ', '.join(self.value(t.elem, addr + i * t.elem.size)
                                   for i in range(t.count)) + '}'
        if t.kind == 'struct':
            return '{' + ', '.join(self.value(ft, addr + off)
                                   for _, off, _, ft in t.fields) + '}'
        if t.kind == 'union':
            _, _, _, ft = t.fields[0]
            for a in range(addr + ft.size, addr + t.size):
                if self.image.byte(a) or a in self.image.relocs:
                    self.problem('$%x: union initialised beyond its first member' % addr)
                    break
            return '{' + self.value(ft, addr) + '}'
        raise ValueError('cannot initialise a %s' % t.kind)

    def zero(self, o):
        """True when the object has no initial value (BSS, or all zero)."""
        if not self.image.initialised(o.addr):
            return True
        return not any(self.image.byte(o.addr + i) for i in range(o.size)) and \
            not any(o.addr + i in self.image.relocs for i in range(-3, o.size))

    def declaration(self, o, storage):
        d = c_ast.Decl(o.name, list(o.decl.quals), list(o.decl.align), storage,
                       list(o.decl.funcspec), copy.deepcopy(o.decl.type), None, None)
        if o.count is not None:
            d.type.dim = c_ast.Constant('int', str(o.count))
        return GEN.visit(d)

    def definition(self, o):
        self.current = o.name
        if o.decl is None:
            head = '%s %s[%d]' % (o.ctype, o.name, o.t.count)
        else:
            head = self.declaration(o, [])
        if self.zero(o):
            return head + ';'
        return head + ' = ' + self.value(o.t, o.addr) + ';'

    def generate(self, headers):
        self.aux_order = []
        self.reloc_as_number = set()
        self.overlays_of()
        body, checks = [], []
        order = sorted(self.objs.values(), key=lambda o: o.addr)
        for o in order:
            if o.container is not None:
                top, hoff = o.container
                body.append('__asm__(".globl %s\\n\\t.set %s, %s + %d");'
                            % (o.name, o.name, top.name, hoff))
                if o.name not in self.declared:
                    self.extra_decls.append(self.declaration(o, ['extern']) + ';')
                # (compared in host/runtime.c: the compiler takes two objects
                # for different ones and would not compare their addresses)
                checks.append('    HostDataPlace("%s", &%s, %s);'
                              % (o.name, o.name, self.inside(top, o.addr - top.addr)))
                continue
            body.append(self.definition(o))
            if o.decl is not None:
                checks.append('    if (sizeof %s != %d)\n        HostDataProblem("%s");'
                              % (o.name, o.t.hsize, o.name))
        # objects only the data points to (found while writing the values)
        while self.aux_order:
            o = self.aux_order.pop(0)
            body.append(self.definition(o))
        for name in sorted(self.reloc_as_number):
            self.problem('%s: relocated longs read as numbers (0 on the host)' % name)
        out = ['/* hostdata.c - generated by tools/gen_hostdata.py from the original',
               ' * executable: the DATA hunk and the data of the code hunk.  Do not',
               ' * edit, do not commit (it contains the texts of the game). */',
               '#include <stdarg.h>', '#include <stddef.h>', '#include "pod.h"']
        out += ['#include "%s"' % h for h in headers]
        out += ['', '/* host/runtime.c */', 'void HostDataProblem(const char *name);',
                'void HostDataPlace(const char *name, const void *alias, const void *place);',
                'int HostDataCheck(void);', '']
        out += self.extra_decls + [''] + body
        out += ['', '/* the layout of the host computed by the generator, checked by the',
                ' * compiler: called by the host main() before the game starts */',
                'int HostDataCheck(void)', '{'] + checks + ['    return 0;', '}']
        return '\n'.join(out) + '\n'


def holds_pointers(t):
    if t.kind == 'ptr':
        return True
    if t.kind == 'array':
        return holds_pointers(t.elem)
    if t.kind in ('struct', 'union'):
        return any(holds_pointers(ft) for _, _, _, ft in t.fields)
    return False


def same_type(a, b):
    """Two types of the same shape (an object that is an element of an array
    under another name)."""
    if a.kind != b.kind or a.size != b.size:
        return False
    if a.kind == 'int':
        return True
    if a.kind == 'ptr':
        return True
    if a.kind == 'array':
        return same_type(a.elem, b.elem)
    return a is b


def host_offset(t, off, inner):
    """The host offset of byte `off' of an object of type t (of the original),
    where an object of type `inner' lies; None when the host cannot have it
    there (it would cross the host layout)."""
    if off == 0 and (same_type(t, inner) or inner.size <= t.size and t.kind == 'int'):
        return 0
    if t.kind == 'array' and t.elem.size:
        i, r = divmod(off, t.elem.size)
        if i >= t.count:
            return None
        sub = host_offset(t.elem, r, inner)
        return None if sub is None else i * t.elem.hsize + sub
    if t.kind == 'struct':
        for _, foff, fhoff, ft in reversed(t.fields):
            if foff <= off:
                if off - foff >= ft.size:
                    return None         # in the padding
                sub = host_offset(ft, off - foff, inner)
                return None if sub is None else fhoff + sub
        return None
    if t.kind == 'union':
        for _, _, _, ft in t.fields:
            sub = host_offset(ft, off, inner)
            if sub is not None:
                return sub
        return None
    if t.kind in ('int', 'ptr') and off + inner.size <= t.size and inner.kind == 'int':
        # bytes inside a number or a pointer: the original reads them as
        # part of it (big-endian); on the host only their place is kept
        return off
    return None


def wrap(text, width=100):
    """Breaks the long initialisers after commas."""
    out = []
    for line in text.split('\n'):
        while len(line) > width:
            k = line.rfind(', ', 0, width)
            if k <= 0:
                break
            out.append(line[:k + 1])
            line = '    ' + line[k + 2:]
        out.append(line)
    return '\n'.join(out)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    exe, out = sys.argv[1], sys.argv[2]
    headers, hdr, units = read_sources()
    g = Generator(exe, os.path.join(HERE, 'names.json'))
    g.load(hdr, units)
    g.sizes()
    text = g.generate(headers)
    for p in g.problems:
        warn(p)
    os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
    open(out, 'w').write(wrap(text))
    print('gen_hostdata: %d objects, %d problems -> %s' % (len(g.objs), len(g.problems), out))


if __name__ == '__main__':
    main()

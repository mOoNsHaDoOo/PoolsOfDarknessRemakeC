#!/usr/bin/env python3
"""Targeted tests of the POD_FIX_BUGS corrections (docs/BUGS.md).

Every test builds the game state that triggers one bug of the original
(players, items, effects, globals: struct layouts of tools/structs.json),
calls the function in the original program and in build/pod_fixed (make
fixed), and checks that the original shows the bug documented in
docs/BUGS.md and the fixed build the intended behaviour (and, where there
is one, that the normal case does not change).

The original is orig/pod.exe (its own machine code: the values left in
registers by a caller are those of the original); with -b it is build/pod,
the normal build of the C (the same results, except where the C reads such
a register with getreg() after the SAS/C code has used it).

The executables run in the emulated 68000 of tools/difftest.py (machine68k,
amitools; its loader: code at $600000/$700000, DATA at the original
addresses).  Calls to other game functions are intercepted: each test gives
the results of the callees it needs (RollDice, FindEffect, ...) or lets
some of them run for real; AmigaOS library calls go to fake bases and are
recorded.  Random rolls are given by the stubs of RollDice/Random.

usage: python3 -I tools/fixtest.py [-v] [-b] [names...]   (default: all tests)
       -v: what each test saw, and the fixes not tested here
       exit status 1 if any test fails
"""
import sys, os, json, struct, argparse, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import difftest as DT
import machine68k as MK

POD = os.path.join(ROOT, 'build/pod')
POD_FIXED = os.path.join(ROOT, 'build/pod_fixed')
ORIG = os.path.join(ROOT, 'orig/pod.exe')
STACK_TOP = 0x1F0000
END_MAGIC = 0x0FF000
HEAP0, HEAP1 = 0x200000, 0x400000
MAXSTEPS = 2000000
# small helpers always executed (unless a test gives a stub for one)
ALWAYS_RUN = {'ClearMem', 'SetMem', 'MoveMem', 'MoveMemLong', 'CopyBytes', 'Abs', 'SignOf',
              'IsOdd'}
SOUND_DRIVER = 0x5b12a      # the sound driver (SndVoiceVolume..), after the runtime

# constants of include/pod_game.h, include/pod_structs.h
SAVE_VS_SPELL = 4
SPELLS_MAGE = 2
DMG_FIRE, DMG_COLD = 0x01, 0x02
EF_BLIND, EF_ACCURSED, EF_POISONED, EF_MENTALLY_ENFEEBLED = 33, 36, 55, 68
EF_DISEASED = 34
EF_HARRASSED_BY_SNAKES, EF_HELPLESS, EF_STRENGTH_DRAIN, EF_HP_DRAIN = 3, 31, 0x2b, 0x2c


# --------------------------------------------------------------------------
# structures (tools/structs.json)

class Structs:
    BASIC = {'UBYTE': 1, 'BYTE': 1, 'char': 1, 'UWORD': 2, 'WORD': 2, 'ULONG': 4, 'LONG': 4}

    def __init__(self):
        d = json.load(open(os.path.join(ROOT, 'tools/structs.json')))
        self.s = {s['name']: s for s in d['structs']}

    def size(self, t):
        if t.endswith('*'):
            return 4
        if t in self.BASIC:
            return self.BASIC[t]
        return self.s[t]['size']

    def field(self, sname, path):
        """'level[2]', 'ability[3].current' -> (offset, size, signed)"""
        off = 0
        t = sname
        for part in path.split('.'):
            idx = None
            if '[' in part:
                part, i = part[:-1].split('[')
                idx = int(i, 0)
            f = next((f for f in self.s[t]['fields'] if f[3] == part), None)
            if f is None:
                raise KeyError('%s.%s' % (t, part))
            off += f[0]
            t = f[1]
            if idx is not None:
                off += idx * self.size(t)
        return off, self.size(t), t in ('BYTE', 'WORD', 'LONG')


ST = Structs()


# --------------------------------------------------------------------------
# emulator

class Call:
    """an intercepted call: the arguments on the stack (16-bit int ABI: a
    word argument takes 2 bytes, a long or pointer 4) and the registers,
    as they were at the call"""
    def __init__(self, emu, name, sp):
        self.emu, self.name, self.sp = emu, name, sp
        self.args = bytes(emu.mem.r_block(sp + 4, 32))
        self.regs = {r: emu.cpu.r_reg(getattr(MK.Register, r))
                     for r in ('D0', 'D1', 'D2', 'D5', 'D6', 'A0', 'A1')}

    def w(self, off):
        return int.from_bytes(self.args[off:off + 2], 'big')

    def ws(self, off):
        v = self.w(off)
        return v - 0x10000 if v & 0x8000 else v

    def l(self, off):
        return int.from_bytes(self.args[off:off + 4], 'big')

    def reg(self, r):
        return self.regs[r]

    def __repr__(self):
        return 'Call(%s, %s)' % (self.name, self.args[:12].hex())


class Timeout(Exception):
    """the call did not return: reason 'timeout' (step budget), an access
    outside the memory or a jump to low memory"""
    def __init__(self, msg, reason):
        Exception.__init__(self, msg)
        self.reason = reason


_MACHINE = []


class Emu:
    """one executable in the emulator.  build/pod and build/pod_fixed: code
    at $700000 with its symbols; orig/pod.exe (no symbols): code at
    $600000, the functions named by tools/names.json, the globals at the
    addresses of build/pod (the same as in the original: symdata)"""
    def __init__(self, path, label=None, symdata=None):
        self.path = path
        self.label = label or os.path.basename(path)
        self.orig = symdata is not None
        if self.orig:
            self.img = DT.Image(path, DT.ACODE, 0x70000)
        else:
            self.img = DT.Image(path, DT.BCODE, align_data=True)
        if not _MACHINE:
            _MACHINE.append(MK.Machine(MK.CPUType.M68000, DT.RAM_KB))
        self.m = _MACHINE[0]
        self.mem, self.cpu = self.m.mem, self.m.cpu
        db = json.load(open(os.path.join(ROOT, 'build/db.json')))
        names = {int(k, 16): v for k, v in json.load(open(os.path.join(ROOT, 'tools/names.json'))).items()}
        self.sym = {}
        if self.orig:
            # data: the symbols of build/pod (same addresses); code: names.json
            lo, hi = symdata.img.code
            self.sym = {n: v for n, v in symdata.img.sym.items() if not lo <= v < hi}
            for a, nm in names.items():
                if 0x10000 <= a < 0x70000:
                    self.sym['_' + nm] = DT.TRUE_ENTRY.get(a, a) - 0x10000 + DT.ACODE
        else:
            self.sym = self.img.sym
        self.entries = {}
        for f in db['functions']:
            a = int(f, 16)
            # game functions and the sound driver; not the runtime library
            # between them (long arithmetic, strings, the AmigaOS stubs)
            if a < DT.RUNTIME or a >= SOUND_DRIVER:
                nm = names.get(a, 'FUN_%05x' % a)
                v = self.sym.get('_' + nm)
                if v is not None:
                    self.entries[v] = nm
        if self.orig:
            self.a4 = 0x77ffe
        else:
            code = bytes(self.img.blobs[0])
            i = code.find(b'\x49\xf9')
            b1 = self.img.bases[1]
            while i >= 0 and not (b1 <= struct.unpack('>I', code[i + 2:i + 6])[0] < b1 + 0x10000):
                i = code.find(b'\x49\xf9', i + 2)
            self.a4 = struct.unpack('>I', code[i + 2:i + 6])[0]
        self.reset()

    # memory ------------------------------------------------------------
    def reset(self):
        mem = self.mem
        mem.w_block(0, bytes(HEAP1))
        for b, blob in zip(self.img.bases, self.img.blobs):
            mem.w_block(b, bytes(blob))
        mem.w_block(0xA00000, bytes(0x60000))
        mem.w16(END_MAGIC, 0x60fe)
        mem.w32(0, STACK_TOP)
        mem.w32(4, 0xA10000)
        for a, b in DT.LIBBASE.items():
            mem.w32(a, b)
        for a, n, vals in DT.LIBFIELDS:
            mem.w_block(a, vals[0].to_bytes(n, 'big'))
        self.heap = HEAP0

    def alloc(self, n):
        a = self.heap
        self.heap = (self.heap + n + 3) & ~3
        self.mem.w_block(a, bytes(n))
        return a

    def addr(self, name):
        v = self.sym.get('_' + name)
        if v is None:
            raise KeyError(name)
        return v

    def wr(self, a, size, v):
        {1: self.mem.w8, 2: self.mem.w16, 4: self.mem.w32}[size](a, v & ((1 << (8 * size)) - 1))

    def rd(self, a, size, signed=False):
        v = {1: self.mem.r8, 2: self.mem.r16, 4: self.mem.r32}[size](a)
        if signed and v >> (8 * size - 1):
            v -= 1 << (8 * size)
        return v

    def set(self, name, v, size):
        """a global variable of size bytes"""
        self.wr(self.addr(name), size, v)

    def get(self, name, size, signed=False):
        return self.rd(self.addr(name), size, signed)

    def setf(self, a, sname, path, v):
        """field path ('level[2]') of the struct sname at a"""
        off, sz, _ = ST.field(sname, path)
        if isinstance(v, (bytes, bytearray)):
            self.mem.w_block(a + off, bytes(v))
        else:
            self.wr(a + off, sz, v)

    def f(self, a, sname, path):
        off, sz, sg = ST.field(sname, path)
        return self.rd(a + off, sz, sg)

    def new(self, sname, **fields):
        a = self.alloc(ST.s[sname]['size'])
        for k, v in fields.items():
            self.setf(a, sname, k, v)
        return a

    def block(self, a, n):
        return bytes(self.mem.r_block(a, n))

    # calls -------------------------------------------------------------
    def call(self, name, *args, stubs=None, run=(), regs=None, ret_size=4, fakes=None,
             max_steps=MAXSTEPS):
        """call a game function; args are (size, value) pairs pushed in
        C order (W(), L()); stubs: callee name ('exec-198' for a library
        call) -> int or f(Call) -> int; callees in run (and ALWAYS_RUN)
        are executed, the other game functions are intercepted (0 or the
        stub's value); fakes: address -> f(Call), code pointers given to
        the game; regs: registers at the entry.  Returns D0 masked to
        ret_size; raises Timeout when the function does not return."""
        cpu, mem = self.cpu, self.mem
        stubs = stubs or {}
        self.calls = []
        self.libcalls = []
        fakes = fakes or {}
        run = (set(run) | ALWAYS_RUN) - set(stubs)
        target = self.addr(name)
        sp = STACK_TOP - 64
        for size, v in reversed(args):
            sp -= size
            self.wr(sp, size, v)
        sp -= 4
        mem.w32(sp, END_MAGIC)
        self.entry_sp = sp
        state = {'steps': 0, 'stop': None}
        entries = self.entries

        trace = self.trace = collections.deque(maxlen=400)

        def hook(pc):
            state['steps'] += 1
            if state['stop']:
                self.m.abort_execute()
                return
            trace.append(pc)
            if pc == END_MAGIC:
                state['stop'] = 'end'
                self.m.abort_execute()
                return
            if pc < 0x10000:
                # an exception (vectors are 0) or a jump through a null pointer
                state['stop'] = 'jump to $%x after $%x' % (pc, trace[-2] if len(trace) > 1 else 0)
                self.m.abort_execute()
                return
            if state['steps'] > max_steps:
                state['stop'] = 'timeout'
                self.m.abort_execute()
                return
            if 0xA00000 <= pc < 0xA60000:
                base = (pc + 0xffff) & ~0xffff
                lib = DT.LIBNAME.get(base, hex(base))
                off = base - pc
                c = Call(self, '%s-%d' % (lib, off), cpu.r_sp())
                self.libcalls.append(c)
                st = stubs.get(c.name, 0)
                self._ret(st(c) if callable(st) else st)
                return
            if pc in fakes:
                c = Call(self, 'fake_%x' % pc, cpu.r_sp())
                self.calls.append(c)
                self._ret(fakes[pc](c) or 0)
                return
            nm = entries.get(pc)
            if nm is not None and pc != target and nm not in run:
                c = Call(self, nm, cpu.r_sp())
                self.calls.append(c)
                st = stubs.get(nm, 0)
                v = st(c) if callable(st) else st
                self._ret(v or 0)

        def invalid(mode, width, addr):
            if not state['stop']:
                state['stop'] = 'access to $%x at $%x' % (addr, trace[-1] if trace else 0)
            self.m.abort_execute()

        cpu.set_instr_hook_callback(hook)
        mem.set_invalid_func(invalid)
        cpu.pulse_reset()
        for r in DT.REGS:
            cpu.w_reg(r, 0)
        cpu.w_reg(MK.Register.A4, self.a4)
        for r, v in (regs or {}).items():
            cpu.w_reg(getattr(MK.Register, r), v & 0xffffffff)
        cpu.w_sr(0x0000)
        cpu.w_usp(sp)
        cpu.w_sp(sp)
        cpu.w_pc(target)
        n = 0
        while not state['stop'] and n < 20000:
            self.m.execute(2000)
            n += 1
        if state['stop'] != 'end':
            raise Timeout('%s in %s: %s' % (name, self.label, state['stop'] or 'cycle limit'),
                          state['stop'] or 'cycle limit')
        d0 = cpu.r_reg(MK.Register.D0)
        return d0 & ((1 << (8 * ret_size)) - 1) if ret_size else None

    def _ret(self, d0):
        cpu, mem = self.cpu, self.mem
        sp = cpu.r_sp()
        cpu.w_reg(MK.Register.D0, d0 & 0xffffffff)
        cpu.w_pc(mem.r32(sp))
        cpu.w_sp(sp + 4)

    def called(self, name):
        return [c for c in self.calls if c.name == name]


FAKE_FN = 0xB00000      # addresses of fake functions (code pointers given to the game)


def W(v):
    return (2, v)


def L(v):
    return (4, v)


# --------------------------------------------------------------------------
# tests

TESTS = []
# fixes of docs/BUGS.md without a test here, and why
NOT_TESTABLE = [
    ('ComputeHealTime', 'no visible effect to test: a member not in good shape repeats the '
     'time of the member before him, and the rest time is the longest of them, so the '
     'repeated value never changes it (the fix only clears the values)'),
]


def test(desc):
    def deco(fn):
        TESTS.append((fn.__name__, desc, fn))
        return fn
    return deco


class Fail(Exception):
    pass


def check(cond, msg):
    if not cond:
        raise Fail(msg)


# player helpers -------------------------------------------------------------

def new_player(e, **fields):
    p = e.new('Player')
    e.setf(p, 'Player', 'status', 0)
    e.setf(p, 'Player', 'active', 1)
    for k, v in fields.items():
        e.setf(p, 'Player', k.replace('__', '.'), v)
    return p


def set_ability(e, p, ab, v):
    e.setf(p, 'Player', 'ability[%d].base' % ab, v)
    e.setf(p, 'Player', 'ability[%d].current' % ab, v)


# ----------------------------------------------------------------------------

@test('ForgetMageSpells clears bit n-1 for magic-user spell n (orig: bit n)')
def forget_mage_spells(o, x):
    def run(e):
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        e.setf(p, 'Player', 'known_spells', b'\xff' * 16)    # every spell known
        e.call('ForgetMageSpells')
        ks = e.block(p + ST.field('Player', 'known_spells')[0], 16)
        bits = [e.rd(e.addr('BitMasks') + i, 1) for i in range(8)]
        return {b for b in range(128) if not ks[b // 8] & bits[b % 8]}
    r = both(o, x, run)
    st = o.addr('SpellTable')
    mage = [n for n in range(1, 0x7f) if o.rd(st + 16 * n, 1) == SPELLS_MAGE]
    check(mage, 'no magic-user spell in SpellTable')
    check(r[0] == set(mage), 'orig: cleared bits %s, expected bit n (the bug) %s' % (sorted(r[0])[:6], mage[:6]))
    check(r[1] == {n - 1 for n in mage}, 'fixed: cleared bits %s, expected bit n-1' % sorted(r[1])[:6])
    return '%d magic-user spells: orig clears spell n+1, fixed spell n' % len(mage)


def both(o, x, fn):
    """run the scenario fn(e) on a fresh memory of each build"""
    out = []
    for e in (o, x):
        e.reset()
        out.append(fn(e))
    return out


def new_gamevars(e, **fields):
    g = e.new('GameVars')
    for k, v in fields.items():
        e.setf(g, 'GameVars', k, v)
    e.set('GameVars', g, 4)
    return g


def link_players(e, players):
    for a, b in zip(players, players[1:]):
        e.setf(a, 'Player', 'next', b)
    e.set('PartyList', players[0] if players else 0, 4)


def new_effect(e, pl, type_, duration=0, param=0):
    ef = e.new('Effect', type=type_, duration=duration, param=param)
    e.setf(ef, 'Effect', 'next', e.f(pl, 'Player', 'effects'))
    e.setf(pl, 'Player', 'effects', ef)
    return ef


@test('AwardExperience: the cleric bonus (+10%) from wisdom 16, not 15')
def award_experience(o, x):
    def run(e, wis):
        new_gamevars(e)
        p = new_player(e, char_class=0)             # CC_CLERIC
        set_ability(e, p, 2, wis)                   # AB_WIS
        link_players(e, [p])
        e.call('AwardExperience', L(1000))
        return e.f(p, 'Player', 'experience')
    r15 = both(o, x, lambda e: run(e, 15))
    r16 = both(o, x, lambda e: run(e, 16))
    check(r15 == [1100, 1000], 'wisdom 15: orig %d, fixed %d (expected 1100, 1000)' % tuple(r15))
    check(r16 == [1100, 1100], 'wisdom 16: orig %d, fixed %d (expected 1100 both)' % tuple(r16))
    return 'wis 15: %s, wis 16: %s' % (r15, r16)


def new_item(e, **fields):
    it = e.new('Item')
    for k, v in fields.items():
        if k == 'spell_slot':
            e.setf(it, 'Item', k, bytes(v))
        elif k == 'name_word':
            e.setf(it, 'Item', k, bytes(v))
        else:
            e.setf(it, 'Item', k, v)
    return it


def link_items(e, items):
    for a, b in zip(items, items[1:]):
        e.setf(a, 'Item', 'next', b)


@test('StackTreasureItem does not merge items that differ in spell slots')
def stack_treasure(o, x):
    def run(e, slot2):
        a = new_item(e, type=5, quantity=1, name_word=[1, 2, 3], spell_slot=[0, 1, 7, 0])
        b = new_item(e, type=5, quantity=1, name_word=[1, 2, 3], spell_slot=[0, 1, slot2, 0])
        link_items(e, [a, b])
        e.set('TreasureItems', a, 4)
        e.call('StackTreasureItem', L(a))
        return e.f(a, 'Item', 'quantity'), len(e.called('FreeItem'))
    diff = both(o, x, lambda e: run(e, 9))
    same = both(o, x, lambda e: run(e, 7))
    check(diff == [(2, 1), (1, 0)], 'different spells: orig %s, fixed %s (expected merged, kept apart)' % tuple(diff))
    check(same == [(2, 1), (2, 1)], 'identical items: orig %s, fixed %s (expected merged in both)' % tuple(same))
    return 'differing: %s; identical: %s' % (diff, same)


@test('JoinItems does not join items that differ in spell slots')
def join_items(o, x):
    def run(e, slot2):
        p = new_player(e)
        a = new_item(e, type=5, quantity=1, name_word=[1, 2, 3], spell_slot=[0, 1, 7, 0])
        b = new_item(e, type=5, quantity=1, name_word=[1, 2, 3], spell_slot=[0, 1, slot2, 0])
        link_items(e, [a, b])
        e.setf(p, 'Player', 'items', a)
        e.set('CurrentPlayer', p, 4)
        e.call('JoinItems', L(a))
        return e.f(a, 'Item', 'quantity'), len(e.called('DestroyItem'))
    diff = both(o, x, lambda e: run(e, 9))
    same = both(o, x, lambda e: run(e, 7))
    check(diff == [(2, 1), (1, 0)], 'different spells: orig %s, fixed %s (expected joined, kept apart)' % tuple(diff))
    check(same == [(2, 1), (2, 1)], 'identical items: orig %s, fixed %s (expected joined in both)' % tuple(same))
    return 'differing: %s; identical: %s' % (diff, same)


@test('FormatLongDigits prints a value with bit 31 set as unsigned')
def format_long_digits(o, x):
    def run(e, value, base):
        out = []
        e.call('FormatLongDigits', L(value), W(0), W(0), W(base), L(FAKE_FN),
               fakes={FAKE_FN: lambda c: out.append(chr(c.w(0) & 0xff))})
        return ''.join(out)
    big = both(o, x, lambda e: run(e, 0x80000000, 10))
    hexv = both(o, x, lambda e: run(e, 0xfffffffe, 16))
    small = both(o, x, lambda e: run(e, 123456, 10))
    check(big[1] == '2147483648' and big[0] != big[1] and len(big[0]) == 1,
          '$80000000: orig %r, fixed %r (expected one odd digit, 2147483648)' % tuple(big))
    check(hexv[1] == 'FFFFFFFE' and len(hexv[0]) == 1, '$FFFFFFFE base 16: orig %r, fixed %r' % tuple(hexv))
    check(small == ['123456', '123456'], '123456: orig %r, fixed %r' % tuple(small))
    return '$80000000: %s; $FFFFFFFE: %s' % (big, hexv)


@test('SharePooledMoney gives a CONTROL_CHARMED member his share')
def share_pooled_money(o, x):
    def run(e):
        a = new_player(e, control=0)
        b = new_player(e, control=0xb3)             # CONTROL_CHARMED
        link_players(e, [a, b])
        pm = e.addr('PooledMoney')
        for t, v in enumerate((100, 10, 4)):
            e.wr(pm + 4 * t, 4, v)
        e.call('SharePooledMoney', run=('CountPartyMembers',))
        coins = lambda p: tuple(e.f(p, 'Player', k) for k in ('platinum', 'gems', 'jewelry'))
        return coins(a), coins(b), tuple(e.rd(pm + 4 * t, 4) for t in range(3))
    r = both(o, x, run)
    check(r[0] == ((50, 5, 2), (0, 0, 0), (0, 0, 0)),
          'orig: %s (expected the charmed share lost)' % (r[0],))
    check(r[1] == ((50, 5, 2), (50, 5, 2), (0, 0, 0)),
          'fixed: %s (expected 50/5/2 each)' % (r[1],))
    return 'orig %s, fixed %s' % (r[0][:2], r[1][:2])


@test('DispelRoll: penalty from the cloud level, not the last effect level')
def dispel_roll(o, x):
    def run(e, caster, cloud, last):
        cl = e.alloc(2)
        e.wr(cl, 1, caster)
        e.set('SpellWorkB', last, 1)                 # EffectLevel
        e.call('DispelRoll', W(cloud), L(cl), stubs={'RollDice': 1})
        return e.get('SpellWorkA', 1)                # DispelChance
    low = both(o, x, lambda e: run(e, 5, 10, 20))
    high = both(o, x, lambda e: run(e, 12, 10, 20))
    check(low == [20, 40], 'caster 5, cloud 10, last effect 20: orig %d%%, fixed %d%% (expected 20, 40)' % tuple(low))
    check(high == [60, 60], 'caster 12, cloud 10: orig %d%%, fixed %d%% (expected 60 both)' % tuple(high))
    return 'chance %s' % low


@test('EffectConSaveBonus: constitution outside 4..20 gives 0 / +5, not D2')
def con_save_bonus(o, x):
    def run(e, con):
        p = new_player(e)
        set_ability(e, p, 4, con)                   # AB_CON
        e.set('SaveRollValue', 10, 1)
        e.set('SavingThrowType', SAVE_VS_SPELL, 1)
        e.call('EffectConSaveBonus', L(p), L(0), W(0), regs={'D2': 0x37})
        return e.get('SaveRollValue', 1, True) - 10
    r = {c: both(o, x, lambda e: run(e, c)) for c in (3, 15, 25)}
    check(r[3] == [0x37, 0], 'con 3: orig +%d, fixed +%d (expected D2=$37, 0)' % tuple(r[3]))
    check(r[25] == [0x37, 5], 'con 25: orig +%d, fixed +%d (expected D2=$37, 5)' % tuple(r[25]))
    check(r[15] == [4, 4], 'con 15: orig +%d, fixed +%d (expected 4)' % tuple(r[15]))
    return str(r)


@test('SpellHold: modifier 0 with no target or more than three, not D2')
def spell_hold(o, x):
    def run(e, n):
        e.set('SpellTargetCount', n, 1)
        e.set('CastingSpell', 0, 1)
        e.call('SpellHold', regs={'D2': 0x7b})
        c = e.called('AffectSpellTargets')
        return c[0].ws(0) if c else None
    r = {n: both(o, x, lambda e: run(e, n)) for n in (0, 2, 3, 5)}
    check(r[0] == [0x7b, 0] and r[5] == [0x7b, 0], '0 / 5 targets: orig %s %s, fixed %s %s (expected $7B, 0)'
          % (r[0][0], r[5][0], r[0][1], r[5][1]))
    check(r[2] == [-1, -1] and r[3] == [0, 0], '2 / 3 targets: %s %s (expected -1, 0)' % (r[2], r[3]))
    return str(r)


@test('PotionOfExtraHealing heals 3d8+3, more than the potion of healing (2d4+2)')
def potion_extra_healing(o, x):
    def run(e, name):
        p = new_player(e)
        e.set('FirstSpellTarget', p, 4)
        dice = []
        def roll(c):
            dice.append((c.ws(0), c.ws(2)))
            return c.ws(0) * c.ws(2)                 # the highest roll
        e.call(name, stubs={'RollDice': roll, 'HealPlayer': 1})
        h = e.called('HealPlayer')
        return dice, h[0].ws(4) if h else None
    ex = both(o, x, lambda e: run(e, 'PotionOfExtraHealing'))
    nh = both(o, x, lambda e: run(e, 'PotionOfHealing'))
    check(ex[0] == ([(2, 4)], 10) and nh[0] == ([(2, 4)], 10),
          'orig: extra %s, healing %s (expected 2d4+2 both)' % (ex[0], nh[0]))
    check(ex[1] == ([(3, 8)], 27) and nh[1] == ([(2, 4)], 10),
          'fixed: extra %s, healing %s (expected 3d8+3, 2d4+2)' % (ex[1], nh[1]))
    return 'extra: %s' % (ex,)


@test('FireShieldColdEffect doubles cold damage on a failed save, not on GameSaved')
def fire_shield_cold(o, x):
    def run(e, saved, game_saved):
        e.set('DamageType', DMG_COLD, 2)
        e.set('DamageAmount', 10, 2)
        e.set('SaveSucceeded', saved, 1)
        e.set('GameSaved', game_saved, 1)
        e.call('FireShieldColdEffect', L(0), L(0), W(0))
        return e.get('DamageAmount', 2)
    r = {(s, g): both(o, x, lambda e: run(e, s, g)) for s in (0, 1) for g in (0, 1)}
    check([r[k][0] for k in sorted(r)] == [20, 10, 20, 10], 'orig: %s (expected doubled when GameSaved is 0)' % r)
    check([r[k][1] for k in sorted(r)] == [20, 20, 10, 10], 'fixed: %s (expected doubled on a failed save)' % r)
    return '(save, GameSaved) -> [orig, fixed] %s' % r


@test('ExpireEffects in camp runs when only member 1 is marked')
def expire_effects_camp(o, x):
    def run(e, mark):
        new_gamevars(e, party_count=2)
        a = new_player(e)
        b = new_player(e)
        link_players(e, [a, b])
        ea = new_effect(e, a, 10, duration=50)
        eb = new_effect(e, b, 10, duration=50)
        e.set('GameMode', 2, 1)                     # GM_CAMP
        mh = e.addr('MemberHasTimers')
        for i in range(8):
            e.wr(mh + i, 1, 0)
        e.wr(mh + mark, 1, 1)
        e.call('ExpireEffects', W(5), W(1))
        return e.f(ea, 'Effect', 'duration'), e.f(eb, 'Effect', 'duration')
    m1 = both(o, x, lambda e: run(e, 1))
    m2 = both(o, x, lambda e: run(e, 2))
    check(m1 == [(50, 50), (45, 50)], 'member 1 marked: orig %s, fixed %s (expected nothing, 50 -> 45)' % tuple(m1))
    check(m2 == [(50, 45), (50, 45)], 'member 2 marked: orig %s, fixed %s (expected 50 -> 45 both)' % tuple(m2))
    return 'member 1: %s' % (m1,)


@test('CountPartyAilments counts the dead and the drained levels')
def count_party_ailments(o, x):
    def run(e):
        a = new_player(e, status=6)                 # STATUS_DEAD
        b = new_player(e)
        e.setf(b, 'Player', 'level_max[2]', 7)
        e.setf(b, 'Player', 'level[2]', 5)
        c = new_player(e, status=7)                 # petrified
        new_effect(e, c, EF_BLIND)
        link_players(e, [a, b, c])
        out = e.alloc(14)
        for i in range(7):
            e.wr(out + 2 * i, 2, 0x5555)
        e.call('CountPartyAilments', *[L(out + 2 * i) for i in range(7)],
               run=('CountDrainedLevels', 'FindEffect'))
        return tuple(e.rd(out + 2 * i, 2) for i in range(7))
    r = both(o, x, run)
    # dead, cursed, blind, enfeebled, poisoned, petrified, drained
    check(r[0] == (0, 0, 1, 0, 0, 1, 0), 'orig: %s (expected dead 0, drained 0)' % (r[0],))
    check(r[1] == (1, 0, 1, 0, 0, 1, 2), 'fixed: %s (expected dead 1, drained 2)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


def train_model(levels, exp, efl, fixed):
    """TrainCharacter's experience cap (human, no FreeTraining): the
    experience left before the confirmation"""
    train, cap, level = set(), 0, 0
    for c in range(7):
        if levels[c] == 0:
            continue
        level = levels[c]
        if efl(level + 1, c) > exp:
            continue
        train.add(c)
        highest = efl(level + 2, c)
        for d in range(7):
            if levels[d] and efl(levels[d] + 1, d) > highest:
                highest = efl(levels[d] + 1, d)
        if exp >= highest and highest > cap:
            cap = highest - 1
    for second in (False, True):
        best, bc = 0, None
        for c in range(7):
            if fixed or second:
                level = levels[c]
            if c in train and efl(level + 1, c) > best:
                best, bc = efl(level + 1, c), c
        if best > 0:
            if fixed or second:
                level = levels[bc]
            nxt = efl(level + 2, bc)
            if nxt > 0 and (second or exp >= nxt) and nxt > cap:
                cap = nxt - 1
    if 0 < cap < exp:
        exp = cap
    return exp, sorted(train)


@test('TrainCharacter (multiclass): first comparison with the level of each class')
def train_multiclass(o, x):
    o.reset()
    cache = {}
    def efl(level, cls):
        k = (level & 0xff, cls)
        if k not in cache:
            v = o.call('ExperienceForLevel', L(0), W(level & 0xff), W(cls))
            cache[k] = v - (1 << 32) if v >> 31 else v
        return cache[k]
    # a fighter/magic-user (classes 2 and 5): look for levels and experience
    # where the two versions of the cap differ
    found = None
    for lf in range(1, 9):
        for lm in range(1, 9):
            levels = [0, 0, lf, 0, 0, lm, 0]
            for exp in sorted({efl(l, c) + d for l in range(2, 12) for c in (2, 5) for d in (0, 1)}):
                if 0 < exp < 0x7fffffff:
                    mb, mf = train_model(levels, exp, efl, False), train_model(levels, exp, efl, True)
                    if mb != mf and mb[1]:
                        found = (levels, exp, mb, mf)
                        break
            if found:
                break
        if found:
            break
    check(found, 'no case found where the cap differs')
    levels, exp, mb, mf = found
    def run(e):
        p = new_player(e, race=5, char_class=13, experience=exp)     # human fighter/magic-user
        for c, l in enumerate(levels):
            e.setf(p, 'Player', 'level[%d]' % c, l)
            e.setf(p, 'Player', 'level_max[%d]' % c, l)
        e.set('CurrentPlayer', p, 4)
        e.set('FreeTraining', 0, 1)
        e.call('TrainCharacter', run=('ExperienceForLevel',),
               stubs={'IsModifyingNewCharacter': 0, 'AskYesNo': 0})
        return e.f(p, 'Player', 'experience'), len(e.called('FormatText'))
    r = both(o, x, run)
    check(r[0][0] == mb[0], 'orig: experience %d, the original rule gives %d' % (r[0][0], mb[0]))
    check(r[1][0] == mf[0], 'fixed: experience %d, the fixed rule gives %d' % (r[1][0], mf[0]))
    check(r[0][1] == r[1][1] == len(mb[1]), 'classes shown: %s (expected %d)' % (r, len(mb[1])))
    return 'levels F%d/M%d exp %d: orig -> %d, fixed -> %d' % (levels[2], levels[5], exp, r[0][0], r[1][0])


@test('CampFix: restoration counted down, cure blindness on the member and counted')
def camp_fix(o, x):
    def run(e):
        cur = new_player(e)
        a = new_player(e)
        e.setf(a, 'Player', 'level[2]', 3)
        e.setf(a, 'Player', 'level_max[2]', 5)       # two levels drained
        b = new_player(e)
        new_effect(e, b, EF_BLIND)
        link_players(e, [a, b])
        e.set('CurrentPlayer', cur, 4)
        # the counters, with a word 0 before each one
        cnt = e.alloc(32)
        names = ('cure_blindness', 'remove_curse', 'raise_dead', 'neutralize_poison',
                 'stone_to_flesh', 'heal', 'restoration', 'resurrection')
        vals = dict(cure_blindness=1, restoration=5)
        ptr = {}
        for i, n in enumerate(names):
            ptr[n] = cnt + 4 * i + 2
            e.wr(ptr[n], 2, vals.get(n, 0))
        def restore(c):
            t = e.get('FirstSpellTarget', 4)
            e.setf(t, 'Player', 'level[2]', e.f(t, 'Player', 'level[2]') + 1)
        removed = []
        # the spell handler table is filled at start-up
        e.wr(e.addr('SpellHandlers') + 4 * 0x66, 4, FAKE_FN)    # SP_RESTORATION
        e.call('CampFix', *[L(ptr[n]) for n in names],
               run=('CountDrainedLevels', 'FindEffect'), fakes={FAKE_FN: restore},
               stubs={'RemoveEffect': lambda c: removed.append((c.l(0), c.ws(4)))})
        who = {cur: 'current', a: 'a', b: 'b'}
        return (e.f(a, 'Player', 'level[2]'), e.rd(ptr['restoration'], 2), e.rd(ptr['cure_blindness'], 2),
                [(who.get(p, hex(p)), t) for p, t in removed])
    r = both(o, x, run)
    check(r[0] == (4, 5, 1, [('current', EF_BLIND)]),
          'orig: %s (expected one restoration, counter 5 untouched, the current player cured, not counted)' % (r[0],))
    check(r[1] == (5, 3, 0, [('b', EF_BLIND)]),
          'fixed: %s (expected two restorations, 5 -> 3, member cured and counted)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


SND_VOICE_SIZE = 0x34


@test('SndStop stops voice->hw_channel, not channel 3 - n')
def snd_stop(o, x):
    def run(e):
        v = e.addr('SndVoices')
        for i, hw in enumerate((2, 0, 3, 1)):
            e.wr(v + SND_VOICE_SIZE * i + 0x2e, 1, hw)
            e.wr(v + SND_VOICE_SIZE * i + 0x32, 1, 0x08 if i in (0, 1) else 0)   # SVF_SAMPLE
        e.call('SndStop')
        return [c.reg('D0') & 0xffff for c in e.called('SndStopChannel')]
    r = both(o, x, run)
    check(r[0] == [3, 2], 'orig: channels %s (expected 3 - n: [3, 2])' % r[0])
    check(r[1] == [2, 0], 'fixed: channels %s (expected hw_channel: [2, 0])' % r[1])
    return 'orig %s, fixed %s' % tuple(r)


@test('SndTick: tempo slide to a slower tempo (signed delta)')
def snd_tick_ramp(o, x):
    def run(e, delta):
        e.set('SndTempoRampTime', 16 << 8, 4)
        e.set('SndTempoRampElapsed', 0, 4)
        e.set('SndTempoStep', 4 << 8, 4)
        e.set('SndTempoRampStart', 0x800, 2)
        e.set('SndTempoRampDelta', delta, 2)
        e.call('SndTick', run=('SndLongMul', 'SndLongDivS', 'SndLongDivU', 'SndLongDivModU'))
        return [c.reg('D0') & 0xffff for c in e.called('SndSetTempo')]
    down = both(o, x, lambda e: run(e, -0x100))
    up = both(o, x, lambda e: run(e, 0x100))
    # a quarter of the slide: $800 + delta / 4
    check(up == [[0x840], [0x840]], 'faster: orig %s, fixed %s (expected $840)' % tuple(up))
    check(down[1] == [0x7c0], 'slower, fixed: %s (expected $7C0)' % down[1])
    check(down[0] != [0x7c0], 'slower, orig: %s (expected the wrong unsigned value)' % down[0])
    return 'slower: orig %s, fixed %s' % ([hex(v) for v in down[0]], [hex(v) for v in down[1]])


@test('SpellPowerWordStun: no permanent stun above 90 hp (nor at 0 or 25)')
def power_word_stun(o, x):
    def run(e, hp):
        p = new_player(e, hp=hp)
        e.set('FirstSpellTarget', p, 4)
        e.call('SpellPowerWordStun', stubs={'RollDice': lambda c: c.ws(0) * c.ws(2), 'SpellCasterLevel': 9})
        a = e.called('ApplySpellEffect')
        return a[0].ws(6) if a else None            # duration (rounds)
    r = {hp: both(o, x, lambda e: run(e, hp)) for hp in (100, 25, 20, 50)}
    check(r[100] == [0, None], '100 hp: orig %s, fixed %s (expected duration 0 = permanent, no stun)' % tuple(r[100]))
    check(r[25] == [0, 16], '25 hp: orig %s, fixed %s (expected 0, 4d4)' % tuple(r[25]))
    check(r[20] == [16, 16] and r[50] == [8, 8], '20 / 50 hp: %s %s (expected 4d4, 2d4)' % (r[20], r[50]))
    return str(r)


@test('ComputeSavingThrows: constitution bonus once for a multiclass character')
def saving_throws(o, x):
    def run(e, levels):
        p = new_player(e)
        set_ability(e, p, 4, 25)                    # +4 to the first kind
        for c, l in levels.items():
            e.setf(p, 'Player', 'level[%d]' % c, l)
        e.call('ComputeSavingThrows', L(p),
               stubs={'ClassLevel': lambda c: e.f(c.l(0), 'Player', 'level[%d]' % c.ws(4))})
        return list(e.block(p + ST.field('Player', 'saving_throw')[0], 5))
    f = both(o, x, lambda e: run(e, {2: 5}))
    m = both(o, x, lambda e: run(e, {5: 5}))
    fm = both(o, x, lambda e: run(e, {2: 5, 5: 5}))
    check(f[0] == f[1] and m[0] == m[1], 'single class differs: fighter %s, mage %s' % (f, m))
    want = [min(a, b) for a, b in zip([v - 4 if i == 0 else v for i, v in enumerate(f[1])],
                                     [v - 4 if i == 0 else v for i, v in enumerate(m[1])])]
    want[0] += 4
    check(fm[1] == want, 'fixed fighter/mage %s, expected %s' % (fm[1], want))
    check(fm[0][0] != fm[1][0] and fm[0][1:] == fm[1][1:], 'orig fighter/mage %s (expected the bonus more than once)' % fm[0])
    return 'fighter/mage: orig %s, fixed %s' % tuple(fm)


@test('DrainLevels on a character without levels drains no class (not D2)')
def drain_levels(o, x):
    def run(e):
        p = new_player(e, experience=1234, hp=5, hp_max=5)
        e.call('DrainLevels', L(p), W(1), regs={'D2': 3}, run=('ExperienceForLevel',))
        return (e.f(p, 'Player', 'experience'), len(e.called('AdjustLevelHitPoints')),
                [c.ws(4) for c in e.called('KnockOut')])
    r = both(o, x, run)
    check(r[0][1] == 1 and r[0][0] != 1234 and r[0][2] == [8],
          'orig: %s (expected class D2 drained: experience changed, AdjustLevelHitPoints, gone)' % (r[0],))
    check(r[1] == (1234, 0, [8]), 'fixed: %s (expected nothing drained, gone)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


MAP_W, MAP_H = 50, 25


def new_map(e, fill=0):
    m = e.alloc(9 + MAP_W * MAP_H)
    e.mem.w_block(m + 9, bytes([fill]) * (MAP_W * MAP_H))
    e.wr(e.addr('Combatants'), 4, m)
    return m


def set_combatants(e, players):
    """Combatants.combatant[n - 1] for n = 1.."""
    for i, p in enumerate(players):
        e.wr(e.addr('Combatants') + 4 + 4 * i, 4, p)


def new_turn(e, pl, **fields):
    t = e.new('CombatTurn')
    for k, v in fields.items():
        e.setf(t, 'CombatTurn', k, v)
    e.setf(pl, 'Player', 'turn', t)
    return t


def map_cell_stub(e, cells, terrain=0x45):
    """CombatMapCell(x, y, &occupant, &terrain): the occupant from cells"""
    def f(c):
        x, y = c.ws(0), c.ws(2)
        e.wr(c.l(4), 1, cells.get((x, y), 0))
        e.wr(c.l(8), 1, terrain)
    return f


@test('PlaceWildGroundTile: the second and third kinds have their own limits')
def place_wild_ground(o, x):
    def run(e):
        tiles = []
        for roll in range(1, 101):
            m = new_map(e)
            rolls = iter([roll, 3, 3])
            e.call('PlaceWildGroundTile', W(3), W(4), W(10), W(2), W(10), W(10), W(1),
                   stubs={'RollDice': lambda c: next(rolls)})
            tiles.append(e.rd(m + 9 + 4 * MAP_W + 3, 1))
        return tiles
    r = both(o, x, run)
    kinds = lambda t: sorted(set(t))
    variants = [[i + 1 for i, t in enumerate(ts) if 0x2d <= t <= 0x31] for ts in r]
    check(not variants[0], 'orig: variants $2D-$31 for rolls %s (expected never)' % variants[0])
    check(variants[1] == list(range(13, 23)), 'fixed: variants for rolls %s (expected 13..22)' % variants[1])
    plain = [[i + 1 for i, t in enumerate(ts) if t == 0x2c] for ts in r]
    check(plain == [list(range(11, 14)), [11, 12]], 'tile $2C for rolls %s (expected 11..13, 11..12)' % plain)
    return 'tiles: orig %s, fixed %s' % ([hex(t) for t in kinds(r[0])], [hex(t) for t in kinds(r[1])])


@test('CombatantDistance keeps the results of the search in progress')
def combatant_distance(o, x):
    def run(e):
        new_map(e)
        a, b, t = new_player(e), new_player(e), new_player(e)
        set_combatants(e, [a, b, t])
        af = e.addr('AreaFound')
        for i, (n, d) in enumerate(((1, 4), (2, 6), (3, 8))):       # the search in progress
            e.mem.w_block(af + 4 * i, bytes([n, d, 0, 0]))
        e.set('AreaCount', 3, 1)
        e.mem.w_block(e.addr('TargetX'), bytes([7, 8, 9, 1]))      # TargetX .. AreaSpell
        def find(c):                                                # the distance search
            e.mem.w_block(af, bytes([2, 2, 0, 0, 3, 10, 0, 0]))
            e.set('AreaCount', 2, 1)
        d = e.call('CombatantDistance', L(a), L(t), ret_size=1,
                   stubs={'FindInArea': find, 'CombatantSize': 1})
        return d, e.block(af, 12).hex(), e.get('AreaCount', 1), e.block(e.addr('TargetX'), 4).hex()
    r = both(o, x, run)
    check(r[0][0] == r[1][0] == 5, 'distance: orig %d, fixed %d (expected 5)' % (r[0][0], r[1][0]))
    check(r[0][1][:16] == '0202000003' '0a0000' and r[0][2] == 2,
          'orig: results %s count %d (expected the distance search left in place)' % r[0][1:3])
    check(r[1][1:3] == ('010400000206000003080000', 3),
          'fixed: results %s count %d (expected the search in progress restored)' % r[1][1:3])
    check(r[0][3] == r[1][3] == '07080901', 'TargetX..AreaSpell: %s %s' % (r[0][3], r[1][3]))
    return 'after: orig %s/%d, fixed %s/%d' % (r[0][1], r[0][2], r[1][1], r[1][2])


@test('LightningBoltPath: a line without length leaving the map ends on the aimed cell')
def lightning_bolt_zero(o, x):
    def run(e):
        new_gamevars(e)
        new_map(e)
        cur = new_player(e)
        e.set('CurrentPlayer', cur, 4)
        e.mem.w_block(e.addr('TargetX'), bytes([60, 10]))         # beyond the right edge
        e.call('LightningBoltPath', W(1), W(5), W(0), regs={'D5': 0x1234, 'D6': 0x0567},
               run=('ClearMem', 'LineInit', 'LineStep'),
               stubs={'CombatantX': 60, 'CombatantY': 10, 'CombatMapCell': map_cell_stub(e, {}, terrain=0)})
        a = e.called('AnimateMissile')
        return [(c.ws(4), c.ws(6)) for c in a]
    r = both(o, x, run)
    if o.label == 'pod':
        # build/pod (-b): getreg() reads D5/D6 after the SAS/C code has
        # used them, not the caller's values: another unset cell
        check(r[0] != [(60, 10)], 'pod: drawn to %s (expected an unset cell)' % r[0])
    else:
        check(r[0] == [(0x1234, 0x567)], 'orig: drawn to %s (expected the caller registers D5/D6)' % r[0])
    check(r[1] == [(60, 10)], 'fixed: drawn to %s (expected the aimed cell 60,10)' % r[1])
    return 'orig %s, fixed %s' % tuple(r)


@test('SpellSummon from a combatant on the map edge does not loop for ever')
def spell_summon_edge(o, x):
    def run(e, ax, ay):
        new_gamevars(e)
        new_map(e)
        caster = new_player(e)
        creature = new_player(e, status=9)               # STATUS_WAITING
        link_players(e, [caster, creature])
        e.set('CurrentPlayer', caster, 4)
        try:
            e.call('SpellSummon', max_steps=300000,
                   stubs={'CombatantX': ax, 'CombatantY': ay, 'CombatantIndex': 2,
                          'ReviveCombatant': 1, 'CombatMapCell': map_cell_stub(e, {})})
        except Timeout as ex:
            return 'loops' if ex.reason == 'timeout' else ex.reason
        pos = e.addr('CombatantPos') + 6 * 2
        return len(e.called('ReviveCombatant')), e.rd(pos, 2, True), e.rd(pos + 2, 2, True)
    edge = both(o, x, lambda e: run(e, 0, 0))
    mid = both(o, x, lambda e: run(e, 10, 10))
    dx, dy = o.rd(o.addr('DirDX'), 1, True), o.rd(o.addr('DirDY'), 1, True)
    check(edge[0] == 'loops', 'corner: orig %s (expected an endless loop)' % (edge[0],))
    check(edge[1] != 'loops' and edge[1][0] == 1 and 0 <= edge[1][1] < MAP_W and 0 <= edge[1][2] < MAP_H,
          'corner: fixed %s (expected placed inside the map)' % (edge[1],))
    check(mid[0] == mid[1] == (1, 10 + dx, 10 + dy), 'middle: %s (expected the first direction)' % (mid,))
    return 'corner: orig %s, fixed %s' % tuple(edge)


@test('ApplySpellToTargets: a missed touch attack cancels only that target damage')
def apply_spell_touch(o, x):
    def run(e):
        st = e.addr('SpellTable')
        spell = next(n for n in range(1, 0x7f) if e.rd(st + 16 * n + 2, 1) == 0xff)
        e.set('CastingSpell', spell, 1)
        cur = new_player(e)
        e.set('CurrentPlayer', cur, 4)
        ts = [new_player(e) for _ in range(3)]
        for i, t in enumerate(ts):
            e.wr(e.addr('SpellTargets') + 4 * (i + 1), 4, t)
        e.set('SpellTargetCount', 3, 1)
        hits = iter([0, 1, 1])
        e.call('ApplySpellToTargets', W(spell), W(1), W(0), W(12), W(DMG_FIRE), L(0),
               stubs={'AttackRoll': lambda c: next(hits)})
        return [ts.index(c.l(0)) + 1 for c in e.called('DamagePlayer')]
    r = both(o, x, run)
    check(r[0] == [], 'orig: damaged %s (expected nobody after the first miss)' % r[0])
    check(r[1] == [2, 3], 'fixed: damaged %s (expected targets 2 and 3)' % r[1])
    return 'damaged: orig %s, fixed %s' % tuple(r)


@test('FindConeTargets: a large creature met twice does not stop the line')
def find_cone_targets(o, x):
    def run(e):
        new_map(e)
        cur = new_player(e)
        e.set('CurrentPlayer', cur, 4)
        ps = [cur] + [new_player(e) for _ in range(3)]
        set_combatants(e, ps)
        cells = {(7, 5): 2, (8, 5): 2, (9, 5): 3, (11, 5): 4}     # 2 is a large creature
        e.call('FindConeTargets', W(5), W(5), W(10), W(5), W(1), W(10),
               run=('ClearMem', 'LineInit', 'LineInitPoints', 'LineStep', 'ClampToCombatMap'),
               stubs={'CombatMapCell': map_cell_stub(e, cells)}, regs={'D7': 0})
        n = e.get('SpellTargetCount', 1)
        return [ps.index(e.rd(e.addr('SpellTargets') + 4 * i, 4)) + 1 for i in range(1, n + 1)]
    r = both(o, x, run)
    check(r[0] == [2], 'orig: targets %s (expected only the large creature)' % r[0])
    check(r[1] == [2, 3, 4], 'fixed: targets %s (expected 2, 3, 4)' % r[1])
    return 'targets: orig %s, fixed %s' % tuple(r)


@test('CombatSweep: no sweep when the target is not among the swept monsters')
def combat_sweep(o, x):
    def run(e, own):
        att = new_player(e)
        new_turn(e, att, sweep_attacks=3)
        tgt = new_player(e)
        m1, m2 = new_player(e), new_player(e)
        set_combatants(e, [att, tgt, m1, m2])
        def sweep_targets(c):
            ids = [3, 4] if own else [2, 3, 4]
            e.mem.w_block(e.addr('NearCombatants'), bytes(ids))
            return len(ids)
        sw = e.call('CombatSweep', L(att), L(tgt), ret_size=1,
                    stubs={'CombatantDistance': 1, 'FindSweepTargets': sweep_targets, 'CombatantIndex': 2})
        return sw, len(e.called('AttackTarget'))
    own = both(o, x, lambda e: run(e, True))
    enemy = both(o, x, lambda e: run(e, False))
    check(own[0] == (1, 2), 'target of the own side, orig: %s (expected a sweep, 2 attacks)' % (own[0],))
    check(own[1] == (0, 0), 'target of the own side, fixed: %s (expected no sweep)' % (own[1],))
    check(enemy[0] == enemy[1] == (1, 3), 'target among them: %s (expected a sweep, 3 attacks)' % (enemy,))
    return 'own side: orig %s, fixed %s' % tuple(own)


@test('PrepareCombatTurn sets the sweep attacks: best warrior level of a person, else 1')
def sweep_attacks(o, x):
    CL_FIGHTER, CL_RANGER, RACE_HUMAN, RACE_MONSTER = 2, 4, 5, 6
    def run(e, race, levels):
        pl = new_player(e, race=race)
        t = new_turn(e, pl)
        def class_level(c):
            return levels.get(c.w(4), 0)
        e.call('PrepareCombatTurn', L(pl), ret_size=0, stubs={'ClassLevel': class_level})
        return e.f(t, 'CombatTurn', 'sweep_attacks')
    fighter = both(o, x, lambda e: run(e, RACE_HUMAN, {CL_FIGHTER: 7, CL_RANGER: 3}))
    mage = both(o, x, lambda e: run(e, RACE_HUMAN, {}))
    monster = both(o, x, lambda e: run(e, RACE_MONSTER, {CL_FIGHTER: 5}))
    check(fighter[0] == mage[0] == monster[0] == 0,
          'orig: %s %s %s (expected never set: 0)' % (fighter[0], mage[0], monster[0]))
    check(fighter[1] == 7, 'fixed, fighter 7 / ranger 3: %s (expected 7)' % fighter[1])
    check(mage[1] == 1 and monster[1] == 1,
          'fixed, no warrior class / monster: %s %s (expected 1, no sweep)' % (mage[1], monster[1]))
    return 'fighter: orig %s, fixed %s' % tuple(fighter)


@test('ResolveAttack: no sweep left after a normal attack (with the sweeps set)')
def sweep_after_attack(o, x):
    def run(e):
        att = new_player(e, attacks=bytes([1, 0]))
        t = new_turn(e, att, sweep_attacks=7, attack_index=1)
        dfd = new_player(e)
        new_turn(e, dfd)
        done = e.alloc(2)
        e.call('ResolveAttack', L(att), L(dfd), W(0), L(done), L(0), ret_size=0)
        return e.f(t, 'CombatTurn', 'sweep_attacks'), len(e.called('AttackRoll'))
    r = both(o, x, run)
    check(r[0] == (7, 1), 'orig: (sweeps, blows) %s (expected (7, 1): never cleared)' % (r[0],))
    check(r[1] == (0, 1), 'fixed: %s (expected (0, 1))' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


@test('AiStepDirection: the computer avoids the stinking cloud unless immune')
def ai_stinking_cloud(o, x):
    def run(e, flags2):
        pl = new_player(e, creature_flags2=flags2)
        new_turn(e, pl, movement_left=20)
        ti = e.addr('CombatTileInfo')
        tile = next(t for t in range(1, 256) if e.rd(ti + 4 * t, 1) == 1)
        def probe(c):
            e.wr(c.l(6), 1, 0)
            e.wr(c.l(10), 1, tile)
            e.wr(c.l(14), 1, 0x1d)                  # CLOUD_STINKING
        off = e.alloc(2)
        return e.call('AiStepDirection', L(pl), W(1), W(0), L(off), ret_size=1,
                      stubs={'ProbeCombatStep': probe, 'FindEffect': 0})
    r = {f: both(o, x, lambda e: run(e, f)) for f in (0, 0x10, 0x08)}
    check(r[0] == [1, 0], 'not immune: orig %d, fixed %d (expected 1: steps in, 0: avoids)' % tuple(r[0]))
    check(r[0x10] == [1, 1] and r[0x08] == [1, 1], 'immune: %s %s (expected 1)' % (r[0x10], r[0x08]))
    return str(r)


@test('MonsterMove: a step pattern out of the table goes straight, not D5')
def monster_move_pattern(o, x):
    def run(e, deviation):
        pl = new_player(e, char_class=2)
        new_turn(e, pl, movement_left=20, initiative=5, step_deviation=deviation)
        e.set('LastMoveDirection', 0xff, 1)
        e.call('MonsterMove', L(pl), regs={'D5': 5},
               stubs={'DirectionToward': 2, 'AiStepDirection': 1, 'CheckCombatHotkeys': 0})
        c = e.called('CenterOnCombatant')
        return c[0].w(4) & 0xff if c else None
    r7 = both(o, x, lambda e: run(e, 7))
    check(r7 == [5, 2], 'pattern 7: orig %s, fixed %s (expected D5 = 5, the target direction 2)' % tuple(r7))
    return 'direction: orig %s, fixed %s' % tuple(r7)


def cstr(e, a, n=41):
    b = e.block(a, n)
    return b.split(b'\0')[0].decode('latin-1')


def is_stack(a):
    return STACK_TOP - 0x40000 <= a < STACK_TOP


@test('TempleRemoveCurse casts remove curse for a cursed character')
def temple_remove_curse(o, x):
    def run(e, cursed):
        p = new_player(e)
        it = new_item(e, type=5, cursed=cursed)
        e.setf(p, 'Player', 'items', it)
        e.set('CurrentPlayer', p, 4)
        e.call('TempleRemoveCurse', stubs={'TempleRefuse': 1})
        return len(e.called('RemoveCurse')), len(e.called('TempleRefuse'))
    c = both(o, x, lambda e: run(e, 1))
    n = both(o, x, lambda e: run(e, 0))
    check(c == [(0, 0), (1, 0)], 'cursed: (casts, asks) orig %s, fixed %s (expected nothing, cast)' % tuple(c))
    check(n == [(1, 1), (1, 1)], 'not cursed, paying anyway: %s (expected asked and cast)' % (n,))
    return 'cursed: orig %s, fixed %s' % tuple(c)


@test('TempleCureBlindness prints "is cured." instead of an unset buffer')
def temple_cure_blindness(o, x):
    def run(e):
        p = new_player(e)
        new_effect(e, p, EF_BLIND)
        e.set('CurrentPlayer', p, 4)
        texts = []
        e.call('TempleCureBlindness', run=('FindEffect',),
               stubs={'PlayerMessage': lambda c: texts.append((c.l(4), cstr(e, c.l(4))))})
        return texts, len(e.called('RemoveEffect'))
    r = both(o, x, run)
    check(len(r[0][0]) == 1 and is_stack(r[0][0][0][0]) and r[0][1] == 1,
          'orig: %s (expected a buffer on the stack)' % (r[0],))
    check(len(r[1][0]) == 1 and r[1][0][0][1] == 'is cured.' and r[1][1] == 1,
          'fixed: %s (expected "is cured.")' % (r[1],))
    return 'orig text at $%x, fixed %r' % (r[0][0][0][0], r[1][0][0][1])


@test('PaladinCureDisease finds and cures the disease')
def paladin_cure_disease(o, x):
    def run(e):
        pal = new_player(e, cure_disease_uses=2)
        t = new_player(e)
        new_effect(e, t, EF_DISEASED)
        link_players(e, [pal, t])
        seen = []
        e.call('PaladinCureDisease', L(pal), run=('FindEffect',),
               stubs={'ChooseCharacter': lambda c: e.wr(c.l(8), 4, t), 'AskYesNo': 1,
                      'CureDiseaseEffects': lambda c: seen.append(e.get('FirstSpellTarget', 4) == t) or 1})
        return seen, len(e.called('AskYesNo')), e.f(pal, 'Player', 'cure_disease_uses')
    r = both(o, x, run)
    check(r[0] == ([], 1, 1), 'orig: %s (expected "not diseased", asked, nothing cured, a use spent)' % (r[0],))
    check(r[1] == ([True], 0, 1), 'fixed: %s (expected the target cured, not asked)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


@test('TempleCureDisease and FullyRestoreParty: DiseaseEffects[0..3], not [1..4]')
def disease_effects(o, x):
    def temple(e, effect):
        p = new_player(e)
        new_effect(e, p, effect)
        e.set('CurrentPlayer', p, 4)
        e.call('TempleCureDisease', run=('FindEffect',))
        return [c.w(4) for c in e.called('RemoveEffect')]

    def restore(e):
        p = new_player(e)
        link_players(e, [p])
        e.call('FullyRestoreParty')
        types = [c.w(4) for c in e.called('RemoveEffect')]
        return types[2:6]       # after the enfeeblement and the blindness
    table = [o.rd(o.addr('DiseaseEffects') + i, 1) for i in range(5)]
    check(table == [EF_HELPLESS, EF_DISEASED, EF_STRENGTH_DRAIN, EF_HP_DRAIN,
                    EF_HARRASSED_BY_SNAKES], 'DiseaseEffects[0..4] = %s' % table)
    h = both(o, x, lambda e: temple(e, EF_HELPLESS))
    d = both(o, x, lambda e: temple(e, EF_DISEASED))
    r = both(o, x, restore)
    check(h == [[], table[:4]], 'helpless only: removed orig %s, fixed %s '
          '(expected "not diseased", the four effects)' % tuple(h))
    check(d == [table[1:5], table[:4]], 'diseased: removed orig %s, fixed %s '
          '(expected [1..4], [0..3])' % tuple(d))
    check(r == [table[1:5], table[:4]], 'FullyRestoreParty: removed orig %s, fixed %s '
          '(expected [1..4], [0..3])' % tuple(r))
    return 'diseased: orig removes %s, fixed %s' % tuple(d)


@test('SpellHeal: the "disease cured" message only with a disease')
def spell_heal_message(o, x):
    def run(e, diseased):
        t = new_player(e, hp=10, hp_max=10)
        if diseased:
            new_effect(e, t, EF_DISEASED)
        e.set('FirstSpellTarget', t, 4)
        e.call('SpellHeal', run=('FindEffect',), stubs={'CureDiseaseEffects': 1, 'CureEffect': 0, 'RollDice': 1})
        return len(e.called('PlayerMessage'))
    h = both(o, x, lambda e: run(e, 0))
    d = both(o, x, lambda e: run(e, 1))
    check(h == [1, 0], 'healthy: messages orig %d, fixed %d (expected 1, 0)' % tuple(h))
    check(d == [1, 1], 'diseased: messages %s (expected 1)' % (d,))
    return 'healthy: orig %d, fixed %d' % tuple(h)


@test('WriteSaveGame writes the characters of a party of 8')
def write_save_game(o, x):
    def run(e, n):
        new_gamevars(e)
        link_players(e, [new_player(e) for _ in range(n)])
        e.call('WriteSaveGame', W(3), stubs={'FileWrite': lambda c: c.ws(6), 'WriteCharacterFile': 1,
                                            'FileSeek': 0x7fffffff})
        return len(e.called('WriteCharacterFile'))
    full = both(o, x, lambda e: run(e, 8))
    three = both(o, x, lambda e: run(e, 3))
    check(full == [0, 8], 'party of 8: characters written orig %d, fixed %d (expected 0, 8)' % tuple(full))
    check(three == [3, 3], 'party of 3: %s (expected 3)' % (three,))
    return 'party of 8: orig %d, fixed %d' % tuple(full)


@test('AddMenuBarGadgets: a bar without words does not read address 0')
def menu_bar_null(o, x):
    def run(e):
        words = e.alloc(4)                          # words[0] = NULL
        prompt = e.alloc(2)                         # ""
        e.mem.w8(0, 0x41)                           # a byte that is not 0 at address 0
        e.call('AddMenuBarGadgets', W(0), L(words), L(prompt), W(0), W(1))
        return len(e.called('AddMenuWordGadgets'))
    r = both(o, x, run)
    check(r == [1, 0], 'word gadgets added: orig %d, fixed %d (expected 1: through NULL, 0)' % tuple(r))
    return 'orig %d, fixed %d' % tuple(r)


@test('InputNumberField passes the colour pair, not the caller\'s D2')
def input_number_colour(o, x):
    def run(e):
        e.call('InputNumberField', L(0), W(3), W(5), regs={'D2': 0x00770000},
               stubs={'InputNumber': 7})
        return [c.w(8) for c in e.called('InputNumber')]
    r = both(o, x, run)
    check(r[0] == [0x77], 'orig: colour %s (expected the high word of D2, $77)' % r[0])
    check(r[1] == [0x53], 'fixed: colour %s (expected COLOUR_PAIR(3, 5) = $53)' % [hex(v) for v in r[1]])
    return 'orig %s, fixed %s' % (hex(r[0][0]), hex(r[1][0]))


@test('LoadGameFromWhere: another key leaves the menu (no source chosen)')
def load_game_other_key(o, x):
    def run(e):
        e.set('SpecialChoiceFlag', 1, 1)
        e.call('LoadGameFromWhere', regs={'A3': 0x123456}, stubs={'ChooseMenu': ord('Q'), 'RequestSaveDisk': 0})
        return [c.l(4) for c in e.called('SetFileExtension')]
    r = both(o, x, run)
    check(r[0] == [0x123456], 'orig: extension %s (expected the caller\'s A3)' % [hex(v) for v in r[0]])
    check(r[1] == [], 'fixed: %s (expected no file name built)' % r[1])
    return 'orig goes on with extension $%x' % r[0][0]


@test('ReadDecodeTable reads the file size also when the buffer exists')
def read_decode_table(o, x):
    def run(e):
        e.set('DecodeTableBuffer', e.alloc(256), 4)
        e.call('ReadDecodeTable', W(4), regs={'D2': 0x40},
               stubs={'FileSize': 100, 'FileRead': lambda c: c.ws(6)})
        return [c.ws(6) for c in e.called('FileRead')]
    r = both(o, x, run)
    check(r == [[0x40], [100]], 'bytes read: orig %s, fixed %s (expected D2 = $40, the size 100)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('PartyMenuKeyHandler: queued keys are read, sound toggled once')
def party_menu_keys(o, x):
    def run(e, queued):
        keys = iter([1] * queued + [0])
        e.set('CurrentPlayer', 0, 4)
        e.call('PartyMenuKeyHandler', W(0), W(0x13),           # KEY_SOUND
               stubs={'KeyPressed': lambda c: next(keys), 'GetKey': ord('x')})
        return len(e.called('ToggleSound')), len(e.called('GetKey'))
    q = both(o, x, lambda e: run(e, 2))
    n = both(o, x, lambda e: run(e, 0))
    check(q[0] == (3, 0), 'two keys queued, orig: (toggles, keys read) %s (expected 3, 0)' % (q[0],))
    check(q[1] == (0, 2), 'two keys queued, fixed: %s (expected the last key used: 0, 2)' % (q[1],))
    check(n == [(1, 0), (1, 0)], 'no key queued: %s (expected one toggle)' % (n,))
    return 'queued: orig %s, fixed %s' % tuple(q)


@test('GiveStartingEquipment: item_count is the items given, no record for empty entries')
def starting_equipment(o, x):
    def run(e):
        blk = e.alloc(256 * 0x14)
        for i in range(256):
            e.wr(blk + 0x14 * i, 1, 5)
        e.set('ItemDataBlock', blk, 4)
        kits = e.addr('StartingKits')
        entries = [e.rd(kits + 2 * n + 1, 1) for n in range(6)]    # the warrior kit (words)
        e.wr(blk + 0x14 * entries[1], 1, 0xff)                  # the second entry: empty record
        given = sum(1 for k, n in enumerate(entries) if n != 0 and k != 1)
        p = new_player(e)
        e.setf(p, 'Player', 'level[2]', 1)                      # a fighter
        e.call('GiveStartingEquipment', L(p), stubs={'NewItem': lambda c: e.alloc(70)})
        return e.f(p, 'Player', 'item_count'), len(e.called('NewItem')), given
    r = both(o, x, run)
    given = r[0][2]
    check(r[0][:2] == (3, 6), 'orig: (item_count, records) %s (expected 3, 6)' % (r[0][:2],))
    check(r[1][:2] == (given, given), 'fixed: %s (expected %d, %d)' % (r[1][:2], given, given))
    return 'orig %s, fixed %s (%d given)' % (r[0][:2], r[1][:2], given)


@test('AddItemToPlayer: with no items the new item is the one joined')
def add_item_empty(o, x):
    def run(e):
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        it = new_item(e, type=5, quantity=3)
        new = []
        refused = e.alloc(2)
        e.call('AddItemToPlayer', L(it), L(refused), regs={'D2': 0x2abcde},
               stubs={'NewItem': lambda c: new.append(e.alloc(70)) or new[-1], 'CannotCarry': 0})
        return [c.l(0) for c in e.called('JoinItems')], new
    r = both(o, x, run)
    check(r[0][0] == [0x2abcde], 'orig: joined %s (expected D2)' % [hex(v) for v in r[0][0]])
    check(r[1][0] == r[1][1], 'fixed: joined %s (expected the new item %s)' % (r[1][0], r[1][1]))
    return 'orig joins $%x' % r[0][0][0]


@test('AskLoseScrollSpells asks before losing a bundle with marked scrolls')
def ask_lose_bundle(o, x):
    def run(e, answer):
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        scroll = new_item(e, type=0x27, spell_slot=[0, 0x80 | 5, 0, 0])
        bundle = new_item(e, type=ord('I'), quantity=1)
        e.setf(bundle, 'Item', 'contents', scroll)
        ok = e.call('AskLoseScrollSpells', L(bundle), ret_size=1,
                    stubs={'ItemHoldsSpells': 1, 'AskYesNo': answer})
        return ok, len(e.called('AskYesNo'))
    no = both(o, x, lambda e: run(e, 0))
    yes = both(o, x, lambda e: run(e, 1))
    check(no[0] == (1, 0) and yes[0] == (1, 0), 'orig: %s %s (expected allowed, never asked)' % (no[0], yes[0]))
    check(no[1] == (0, 1) and yes[1] == (1, 1), 'fixed: no %s, yes %s (expected asked, the answer kept)' % (no[1], yes[1]))
    return 'answer no: orig %s, fixed %s' % tuple(no)


@test('ShopMenu redraws the screen after Pool')
def shop_menu_pool(o, x):
    def run(e):
        choices = iter([3, 6])                                  # SHOP_POOL, SHOP_EXIT
        e.call('ShopMenu', stubs={'WaitContinue': lambda c: next(choices)})
        return len(e.called('RedrawScreen')), len(e.called('PoolPartyMoney'))
    r = both(o, x, run)
    check(r == [(1, 1), (2, 1)], 'redraws (with the first one): orig %s, fixed %s (expected 1, 2)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('TreasureMenu casts detect only with a detect spell found')
def treasure_detect(o, x):
    def run(e):
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        choices = iter([4, 5])                                  # TREASURE_DETECT, TREASURE_EXIT
        e.call('TreasureMenu', regs={'D5': 0x33},
               stubs={'WaitContinue': lambda c: next(choices), 'TreasurePartyPicked': 0})
        return [c.w(0) & 0xff for c in e.called('CastSpell')]
    r = both(o, x, run)
    check(r == [[0x33], []], 'spells cast: orig %s, fixed %s (expected D5 = $33, none)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('AppraiseGems: a kept jewel is given to a character without items')
def appraise_jewel(o, x):
    def run(e):
        p = new_player(e, jewelry=1)
        e.set('CurrentPlayer', p, 4)
        choices = iter([1, 1])                                  # jewelry, keep
        new = []
        e.call('AppraiseGems', L(e.alloc(2)),
               stubs={'ChooseMenu': lambda c: next(choices), 'RollDice': 50, 'Random': 0,
                      'WouldBeOverloaded': 0, 'NewItem': lambda c: new.append(e.alloc(70)) or new[-1]})
        return e.f(p, 'Player', 'items'), new
    r = both(o, x, run)
    check(len(r[0][1]) == 1 and r[0][0] == 0, 'orig: items $%x (expected the jewel lost)' % r[0][0])
    check(len(r[1][1]) == 1 and r[1][0] == r[1][1][0], 'fixed: items $%x (expected the jewel)' % r[1][0])
    return 'orig items $%x, fixed $%x' % (r[0][0], r[1][0])


@test('AppraiseGems: a value off the table starts from 0, not D2')
def appraise_gem_value(o, x):
    def run(e):
        p = new_player(e, gems=1)
        e.set('CurrentPlayer', p, 4)
        choices = iter([0, 0])                                  # gem, sell
        e.call('AppraiseGems', L(e.alloc(2)), regs={'D2': 0x1234},
               stubs={'ChooseMenu': lambda c: next(choices), 'RollDice': 101, 'WouldBeOverloaded': 0})
        return [c.ws(0) for c in e.called('AddPlatinum')]
    r = both(o, x, run)
    check(r == [[0x1234], [0]], 'value sold: orig %s, fixed %s (expected D2 = $1234, 0)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('CheckCombatOutcome (demo): loot and experience collected once')
def combat_outcome_demo(o, x):
    def run(e):
        new_gamevars(e)
        ps = [new_player(e) for _ in range(3)]
        for p in ps:
            new_turn(e, p)
        link_players(e, ps)
        e.set('DemoMode', 1, 1)
        e.call('CheckCombatOutcome')
        return len(e.called('CollectMonsterLoot')), len(e.called('AwardExperience'))
    r = both(o, x, run)
    check(r == [(3, 3), (1, 1)], 'collected: orig %s, fixed %s (expected once per member, once)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('CheckCombatOutcome (party lost): every member is removed')
def combat_outcome_lost(o, x):
    def run(e):
        new_gamevars(e)
        ps = [new_player(e, status=6, active=0) for _ in range(3)]
        mon = new_player(e, status=6, active=0, combat_side=1)
        for p in ps:
            new_turn(e, p)
        new_turn(e, mon, not_party=1)
        link_players(e, ps + [mon])
        removed = []
        def remove(c):
            # the record goes back to the pool: its link is gone
            cur = e.get('CurrentPlayer', 4)
            removed.append(ps.index(cur) + 1 if cur in ps else hex(cur))
            e.setf(cur, 'Player', 'next', 0)
        e.call('CheckCombatOutcome', stubs={'RemoveCurrentMember': remove})
        return removed
    r = both(o, x, run)
    check(r == [[1], [1, 2, 3]], 'removed: orig %s, fixed %s (expected only the first, all three)' % tuple(r))
    return 'orig %s, fixed %s' % tuple(r)


@test('MonsterTurn keeps a target of the other side')
def monster_turn_target(o, x):
    def run(e):
        new_map(e)
        mon = new_player(e, combat_side=1)
        new_turn(e, mon, initiative=5)
        tgt = new_player(e, combat_side=0)
        other = new_player(e, combat_side=0)
        new_turn(e, tgt)
        new_turn(e, other)
        e.setf(e.f(mon, 'Player', 'turn'), 'CombatTurn', 'target', tgt)
        set_combatants(e, [mon, tgt, other])
        def near(c):
            e.wr(e.addr('NearCombatants'), 1, 3)
            return 1
        def attack(c):
            e.wr(c.l(14), 1, 1)                     # the turn is over
        e.call('MonsterTurn', L(mon), ret_size=1,
               stubs={'CanAttack': 1, 'LineOfSight': 1, 'CombatantsNear': near, 'RollDice': 1,
                      'CombatantDistance': 1, 'AttackTarget': attack})
        who = {tgt: 'target', other: 'other'}
        return [who.get(c.l(4), hex(c.l(4))) for c in e.called('AttackTarget')], len(e.called('CanAttack'))
    r = both(o, x, run)
    check(r[0] == (['other'], 0), 'orig: attacks %s (expected its target dropped, one near picked)' % (r[0],))
    check(r[1] == (['target'], 1), 'fixed: attacks %s (expected its own target)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


@test('ReadImportParty: a member not read whole does not join the party')
def read_import_party(o, x):
    def run(e):
        e.set('PartyList', 0, 4)
        party, made = [], []
        def pool_alloc(c):
            a = e.alloc(404)
            made.append(a)
            e.wr(c.l(0), 4, a)
        def file_read(c):
            e.wr(c.l(2), 2, 2)                      # two members
            return c.ws(6)
        reads = iter([1, 0])
        def add(c):
            party.append(c.l(0))
            e.set('PartyList', party[0], 4)
        def remove(c):
            party.pop(0)
            e.set('PartyList', party[0] if party else 0, 4)
        ok = e.call('ReadImportParty', W(3), ret_size=2,
                    stubs={'FileSeek': lambda c: c.l(2), 'FileRead': file_read, 'PoolAlloc': pool_alloc,
                           'ReadImportCharacter': lambda c: next(reads), 'AddToParty': add,
                           'RemoveCurrentMember': remove})
        return ok, [made.index(c.l(0)) + 1 for c in e.called('AddToParty')], \
            [made.index(c.l(0)) + 1 for c in e.called('PoolFree') if c.l(0) in made]
    r = both(o, x, run)
    check(r[0] == (0, [1, 2], []), 'orig: (ok, joined, freed) %s (expected the bad member joined)' % (r[0],))
    check(r[1] == (0, [1], [2]), 'fixed: %s (expected the bad member freed, not joined)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


SND_CHANNEL_SIZE = 0x14


def new_channel(e, bend=0x2000, rng=2):
    ch = e.alloc(SND_CHANNEL_SIZE)
    e.wr(ch + 0x08, 2, bend)
    e.wr(ch + 0x0c, 1, rng)
    return ch


@test('SndPitchBend keeps the carry of the low byte')
def snd_pitch_bend(o, x):
    def run(e, d1, d2):
        ch = new_channel(e)
        msg = e.alloc(2)
        e.mem.w_block(msg, bytes([d1, d2]))
        e.call('SndPitchBend', regs={'A0': ch, 'A1': msg})
        return e.rd(ch + 0x08, 2), e.rd(ch + 0x0a, 2, True)
    carry = both(o, x, lambda e: run(e, 0x90, 0x41))
    midi = both(o, x, lambda e: run(e, 0x30, 0x41))
    want = (0x41 << 7) + 0x90
    check(carry[0][0] == ((0x41 << 7) & 0xff00) | (want & 0xff) and carry[1][0] == want,
          'data $90/$41: bend orig $%x, fixed $%x (expected the carry lost, $%x)'
          % (carry[0][0], carry[1][0], want))
    check(midi[0] == midi[1], 'MIDI data below $80: %s' % (midi,))
    return 'bend orig $%x, fixed $%x' % (carry[0][0], carry[1][0])


@test('SndControlChange: pitch range with the wheel below the centre (signed)')
def snd_control_change(o, x):
    def run(e, bend):
        ch = new_channel(e, bend=bend, rng=0)
        msg = e.alloc(2)
        e.mem.w_block(msg, bytes([6, 2]))           # data entry: range 2
        e.call('SndControlChange', regs={'A0': ch, 'A1': msg})
        return e.rd(ch + 0x0a, 2, True)
    def bend_ref(e, bend):
        ch = new_channel(e, rng=2)
        msg = e.alloc(2)
        e.mem.w_block(msg, bytes([bend & 0x7f, bend >> 7]))
        e.call('SndPitchBend', regs={'A0': ch, 'A1': msg})
        return e.rd(ch + 0x0a, 2, True)
    below = both(o, x, lambda e: run(e, 0x1000))
    above = both(o, x, lambda e: run(e, 0x3000))
    ref_b = both(o, x, lambda e: bend_ref(e, 0x1000))
    ref_a = both(o, x, lambda e: bend_ref(e, 0x3000))
    check(below[1] == ref_b[1] == -256 and below[0] != below[1],
          'below the centre: offset orig %d, fixed %d (expected %d as SndPitchBend)' % (below[0], below[1], ref_b[1]))
    check(above[0] == above[1] == ref_a[0], 'above the centre: %s (expected %d)' % (above, ref_a[0]))
    return 'below: orig %d, fixed %d' % tuple(below)


@test('SndInit on Kickstart 1.x PAL: PAL clock, not the V36 E clock field')
def snd_init_pal(o, x):
    # a value of the E clock field that is not the PAL one / 5 (on exec
    # V34 the field does not exist: whatever lies there)
    eclock = 123456
    def run(e, version):
        e.wr(0xA10014, 2, version)                  # exec lib_Version
        e.wr(0xA300CE, 2, 4)                        # graphics DisplayFlags: PAL
        e.wr(0xA10238, 4, eclock)                   # ex_EClockFrequency
        e.call('SndInit', run=('SndLongDivU', 'SndLongDivModU'),
               stubs={'exec-198': lambda c: e.alloc(c.reg('D0') & 0xffff)})
        return e.get('SndTimerClock', 4)
    old = both(o, x, lambda e: run(e, 34))
    new = both(o, x, lambda e: run(e, 37))
    check(old == [eclock * 5, 3546895], 'V34 PAL: orig %d, fixed %d (expected E clock x 5, 3546895)' % tuple(old))
    check(new == [eclock * 5] * 2, 'V37: %s (expected the E clock x 5)' % (new,))
    return 'V34: orig %d, fixed %d' % tuple(old)


@test('CombatSpellTargets: stinking cloud looks at every combatant in reach')
def combat_spell_targets(o, x):
    def run(e, spell):
        new_gamevars(e)
        new_map(e)
        e.set('AreaTargetGrid', e.alloc(37 * 37 * 2), 4)
        caster = new_player(e, combat_side=1)
        new_turn(e, caster)
        e.set('CurrentPlayer', caster, 4)
        st = e.addr('SpellTable')
        radius = e.rd(st + 16 * spell + 6, 1) - 8
        reach = 3 + radius
        edge = new_player(e)                                # reach away, beyond span (3)
        near = new_player(e)
        pos = {caster: (20, 10), edge: (20 - reach, 10 - reach), near: (19, 9)}
        link_players(e, [caster, edge, near])
        e.call('CombatSpellTargets', W(spell), L(e.alloc(10)), ret_size=1,
               stubs={'SpellRange': 3, 'IsPartySide': 0, 'AiSpellWorth': 0,
                      'CombatantX': lambda c: pos[c.l(0)][0], 'CombatantY': lambda c: pos[c.l(0)][1]})
        who = {caster: 'caster', edge: 'edge', near: 'near'}
        return sorted(who[c.l(0)] for c in e.called('AiSpellWorth'))
    sc = both(o, x, lambda e: run(e, 0x22))                 # SP_STINKING_CLOUD
    ck = both(o, x, lambda e: run(e, 0x5b))                 # SP_CLOUD_KILL
    check(sc[0] == ['caster', 'near'], 'stinking cloud, orig: %s (expected the edge combatant skipped)' % sc[0])
    check(sc[1] == ['caster', 'edge', 'near'], 'stinking cloud, fixed: %s (expected all three)' % sc[1])
    check(ck[0] == ck[1] == ['caster', 'edge', 'near'], 'cloudkill: %s (expected all three)' % (ck,))
    return 'stinking cloud: orig %s, fixed %s' % tuple(sc)


def pool_alloc_stub(e, made, size=70):
    def f(c):
        a = e.alloc(size)
        made.append(a)
        e.wr(c.l(0), 4, a)
    return f


@test('ReadImportCharacter: a failed read of a bundle is not forgotten')
def read_import_character(o, x):
    def run(e):
        pl = new_player(e)
        e.set('LoadTarget', pl, 4)
        n = [0]
        def file_read(c):
            n[0] += 1
            if n[0] == 2:                           # the first item: a bundle, read short
                e.wr(c.l(2) + 46, 1, ord('I'))
                e.wr(c.l(2) + 58, 1, 1)
                return c.ws(6) - 1
            return c.ws(6)
        made = []
        ok = e.call('ReadImportCharacter', W(3), ret_size=1,
                    stubs={'FileRead': file_read, 'PoolAlloc': pool_alloc_stub(e, made),
                           'ConvertImportCharacter': lambda c: e.setf(c.l(4), 'Player', 'items', 1),
                           'CountPartyContainerItems': 0})
        return ok, n[0]
    r = both(o, x, run)
    check(r[0][0] == 1, 'orig: result %d (expected success: the error forgotten)' % r[0][0])
    check(r[1][0] == 0, 'fixed: result %d (expected failure)' % r[1][0])
    return 'orig %s, fixed %s (result, reads)' % tuple(r)


@test('ReadCharacterFile: after an error the scrolls of a bundle are freed by its quantity')
def read_character_file(o, x):
    def run(e):
        pl = new_player(e)
        e.set('LoadTarget', pl, 4)
        e.set('FreeingItem', new_item(e, quantity=1), 4)     # the last vault item
        n = [0]
        def file_read(c):
            n[0] += 1
            buf, size = c.l(2), c.ws(6)
            if n[0] == 1:                           # the record: two items, no effects
                e.setf(buf, 'Player', 'items', 2)
                e.setf(buf, 'Player', 'effects', 0)
            elif n[0] == 2:                         # a bundle of three scrolls (from Item.type on)
                e.wr(buf, 1, ord('I'))
                e.wr(buf + 12, 1, 3)
            elif n[0] == 6:                         # the second item: read error
                return 0
            return size
        made = []
        e.call('ReadCharacterFile', W(3), ret_size=1,
               stubs={'FileRead': file_read, 'PoolAlloc': pool_alloc_stub(e, made),
                      'CountPartyContainerItems': 0})
        freed = [c.l(0) for c in e.called('PoolFree')]
        return len(made), sum(1 for a in freed if a in made)
    r = both(o, x, run)
    # 5 records: the bundle, three scrolls, the second item
    check(r[0] == (5, 3), 'orig: (allocated, freed) %s (expected 1 scroll of 3 freed: 3)' % (r[0],))
    check(r[1] == (5, 5), 'fixed: %s (expected all 5 freed)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)



@test('ComputeEnemyStrength: the % of hit points left also above 3276 (32-bit product)')
def enemy_strength(o, x):
    def run(e, hps):
        mons = [new_player(e, combat_side=1, hp=hp, hp_max=mx) for hp, mx in hps]
        link_players(e, mons)
        e.call('ComputeEnemyStrength', ret_size=0)
        return e.get('EnemyStrength', 1)
    big = both(o, x, lambda e: run(e, [(250, 250)] * 14))     # 3500 hit points, all left
    small = both(o, x, lambda e: run(e, [(100, 200), (200, 200)]))
    check(big[0] == 5, 'orig, 3500 of 3500: %d (expected 5: 70000 cut to 16 bits)' % big[0])
    check(big[1] == 100, 'fixed, 3500 of 3500: %d (expected 100)' % big[1])
    check(small == [75, 75], '300 of 400: %s (expected 75 in both)' % (small,))
    return '3500 of 3500: orig %d, fixed %d' % tuple(big)


@test('AiPickTarget: after a candidate is dropped the scan goes on to the next one')
def ai_pick_target(o, x):
    def run(e):
        new_map(e)
        pl = new_player(e, combat_side=1)
        new_turn(e, pl)
        a, b, c = new_player(e), new_player(e), new_player(e)
        set_combatants(e, [a, b, c])
        def near(cl):
            e.mem.w_block(e.addr('NearCombatants'), bytes([1, 2, 3]))
            return 3
        found = e.call('AiPickTarget', L(pl), W(0xff), W(0), W(0), W(0), ret_size=1,
                       stubs={'CombatantsNear': near, 'RollDice': 3,
                              'CanAttack': lambda cl: 1 if cl.l(4) == b else 0})
        who = {a: 'a', b: 'b', c: 'c', 0: None}
        tried = [who[cl.l(4)] for cl in e.called('CanAttack')]
        return found, who[e.f(e.f(pl, 'Player', 'turn'), 'CombatTurn', 'target')], tried
    r = both(o, x, run)
    check(r[0][:2] == (0, None), 'orig: %s (expected no target: b never tried)' % (r[0],))
    check(r[1][:2] == (1, 'b'), 'fixed: %s (expected b found after c and a)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)


@test('InitCombatants: an extra ally without morale gets the monsters\' morale, not the party count')
def init_combatants_morale(o, x):
    def run(e, control):
        new_gamevars(e, party_count=1, monster_morale=40)
        member = new_player(e)
        ally = new_player(e, control=control)
        link_players(e, [member, ally])
        def pool_alloc(c):
            e.wr(c.l(0), 4, e.alloc(c.w(4)))
        e.call('InitCombatants', ret_size=0, stubs={'PoolAlloc': pool_alloc})
        return e.f(ally, 'Player', 'control')
    none = both(o, x, lambda e: run(e, 0))
    valid = both(o, x, lambda e: run(e, 0x85))
    check(none[0] == 0x81, 'orig, no morale: control $%x (expected $81: the party count)' % none[0])
    check(none[1] == 0xa8, 'fixed, no morale: control $%x (expected $a8: morale 40)' % none[1])
    check(valid == [0x85, 0x85], 'valid morale: %s (expected kept)' % (valid,))
    return 'no morale: orig $%x, fixed $%x' % tuple(none)


@test('AttackByMoving and AimSelectTarget try a sweep before the attack')
def sweep_player_attacks(o, x):
    def run(e, fn, sweeps):
        new_map(e)
        att = new_player(e)
        new_turn(e, att)
        tgt = new_player(e, combat_side=1)
        new_turn(e, tgt)
        done = e.alloc(2)
        stubs = {'HasRangedWeapon': 0, 'ConfirmAttack': 1, 'CombatSweep': sweeps,
                 'ResetCombatTurn': 1}
        if fn == 'AttackByMoving':
            e.call(fn, L(att), L(tgt), L(done), ret_size=0, stubs=stubs)
        else:
            e.call(fn, L(att), L(tgt), W(1), L(done), L(e.alloc(16)), ret_size=0, stubs=stubs)
        return (len(e.called('CombatSweep')), len(e.called('AttackTarget')),
                e.rd(done, 1))
    out = {}
    for fn in ('AttackByMoving', 'AimSelectTarget'):
        sw = both(o, x, lambda e: run(e, fn, 1))
        no = both(o, x, lambda e: run(e, fn, 0))
        check(sw[0][:2] == (0, 1), '%s orig: (sweeps, attacks) %s (expected no sweep tried)'
              % (fn, sw[0][:2]))
        check(sw[1] == (1, 0, 1), '%s fixed, sweeping: %s (expected swept, turn over)' % (fn, sw[1]))
        check(no[1][:2] == (1, 1), '%s fixed, no sweep: %s (expected the normal attack)'
              % (fn, no[1][:2]))
        out[fn] = (sw[0][:2], sw[1][:2])
    return ' '.join('%s %s' % kv for kv in out.items())
CC_CLERIC_FIGHTER = 8
CL_FIGHTER, CL_MAGE, CL_THIEF = 2, 5, 6


@test('ApplyAbilityLimits: wisdom at least 13 for the multi-class clerics')
def ability_limits_wisdom(o, x):
    def run(e, cls):
        p = new_player(e, race=5, sex=0, age=0, char_class=cls)   # RACE_HUMAN, young
        set_ability(e, p, 2, 10)                                  # AB_WIS
        e.call('ApplyAbilityLimits', W(2), L(p))
        return e.f(p, 'Player', 'ability[2].current')
    multi = both(o, x, lambda e: run(e, CC_CLERIC_FIGHTER))
    single = both(o, x, lambda e: run(e, 0))                      # CC_CLERIC
    check(multi[0] < 13, 'cleric/fighter: orig %d (expected below 13, the bug)' % multi[0])
    check(multi[1] == 13, 'cleric/fighter: fixed %d (expected 13)' % multi[1])
    check(single[0] == single[1] < 13, 'cleric: orig %d, fixed %d (expected the same, below 13)'
          % tuple(single))
    return 'cleric/fighter: orig %d, fixed %d; cleric: %s' % (multi[0], multi[1], single)


@test('DrainLevels: on a tie the class that needs more experience loses the level')
def drain_levels_tie(o, x):
    def run(e):
        p = new_player(e, hp=20, hp_max=20)
        e.setf(p, 'Player', 'level[%d]' % CL_FIGHTER, 5)
        e.setf(p, 'Player', 'level[%d]' % CL_MAGE, 5)
        xp = {CL_FIGHTER: 1000, CL_MAGE: 2000}                   # by class, any level
        e.call('DrainLevels', L(p), W(1),
               stubs={'ExperienceForLevel': lambda c: xp.get(c.w(6), 500)})
        return e.f(p, 'Player', 'level[%d]' % CL_FIGHTER), e.f(p, 'Player', 'level[%d]' % CL_MAGE)
    r = both(o, x, run)
    check(r[0] == (4, 5), 'orig: fighter/mage levels %s (expected the fighter drained: 4, 5)'
          % (r[0],))
    check(r[1] == (5, 4), 'fixed: fighter/mage levels %s (expected the mage drained: 5, 4)'
          % (r[1],))
    return 'orig %s, fixed %s (fighter, mage)' % tuple(r)


@test('EclDamage: a failed saving throw takes the full damage, a successful one half (with the flag)')
def ecl_damage_save(o, x):
    def run(e, flags):
        new_gamevars(e, party_count=2)
        a, b = new_player(e, hp=50, hp_max=50), new_player(e, hp=50, hp_max=50)
        link_players(e, [a, b])
        e.set('CurrentPlayer', a, 4)
        ops = {1: flags, 2: 2, 3: 6, 4: 0, 5: 0}      # flags, 2d6 + 0, save type 0
        e.call('EclDamage', ret_size=0,
               stubs={'EclEvalOperand': lambda c: ops[c.w(0)], 'RollDice': 10,
                      'SavingThrow': lambda c: 1 if c.l(0) == b else 0})
        who = {a: 'a', b: 'b'}
        return sorted((who[c.l(2)], c.w(0)) for c in e.called('ShowDamage'))
    half = both(o, x, lambda e: run(e, 0xd0))    # throw, every member, half on a save
    plain = both(o, x, lambda e: run(e, 0xc0))   # throw, every member
    check(half[0] == [('a', 5), ('b', 10)], 'orig, flag $D0: %s (expected a failed 5, b saved 10)'
          % (half[0],))
    check(half[1] == [('a', 10), ('b', 5)], 'fixed, flag $D0: %s (expected a failed 10, b saved 5)'
          % (half[1],))
    check(plain[0] == [('a', 5)], 'orig, flag $C0: %s (expected a failed 5)' % (plain[0],))
    check(plain[1] == [('a', 10)], 'fixed, flag $C0: %s (expected a failed 10)' % (plain[1],))
    return '$D0: orig %s, fixed %s' % tuple(half)


@test('EclCampMenu draws the party icon only on the overland map with the full frame')
def ecl_camp_icon(o, x):
    def run(e, dungeon, full):
        new_gamevars(e, dungeon_area=dungeon, full_frame=full)
        e.call('EclCampMenu', ret_size=0)
        return len(e.called('DrawOverlandParty'))
    no_map = both(o, x, lambda e: run(e, 0, 0))
    dungeon = both(o, x, lambda e: run(e, 1, 1))
    overland = both(o, x, lambda e: run(e, 0, 1))
    check(no_map == [1, 0], 'overland without the full frame: %s (expected orig 1, fixed 0)'
          % (no_map,))
    check(dungeon == [1, 0], 'dungeon with full_frame 1: %s (expected orig 1, fixed 0)'
          % (dungeon,))
    check(overland == [1, 1], 'overland map: %s (expected 1 in both)' % (overland,))
    return 'icons drawn (orig, fixed): %s %s %s' % (no_map, dungeon, overland)


@test('EclWriteStringVar: at most 15 characters into the name of the character')
def ecl_write_name(o, x):
    text = b'ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMN'      # 40 characters (INPUT STRING)
    def run(e, t):
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        s = e.alloc(64)
        e.mem.w_block(s, t + b'\0')
        off = ST.field('Player', 'name')[0]
        e.call('EclWriteStringVar', W(0x401), L(s), ret_size=0, run=('StrLength', 'EclVarRegion'))
        return cstr(e, p + off, 16), e.block(p + off + 16, 32) != bytes(32)
    r = both(o, x, lambda e: run(e, text))
    short = both(o, x, lambda e: run(e, b'BOB'))
    check(r[0][1], 'orig: the fields after the name unchanged (expected overwritten)')
    check(r[1] == (text[:15].decode(), False), 'fixed: %s (expected the first 15 characters, '
          'nothing after the name)' % (r[1],))
    check(short == [('BOB', False)] * 2, 'short name: %s' % (short,))
    return 'orig %s, fixed %s' % (r[0], r[1])
@test('RetryFileAccess: giving up after a failed write returns 0, not success')
def retry_file_access(o, x):
    def run(e, written):
        r = e.call('RetryFileAccess', L(e.alloc(16)), L(FAKE_FN), ret_size=1,
                   stubs={'TryLoadFile': written, 'ChooseMenu': 1})      # ENTRY_EXIT
        return r
    gave_up = both(o, x, lambda e: run(e, 0))
    ok = both(o, x, lambda e: run(e, 1))
    check(gave_up[0] == 1, 'given up, orig: %d (expected 1, the bug)' % gave_up[0])
    check(gave_up[1] == 0, 'given up, fixed: %d (expected 0)' % gave_up[1])
    check(ok == [1, 1], 'written: %s (expected 1 for both)' % ok)
    return 'given up: orig %d, fixed %d' % tuple(gave_up)


@test('PrintTextBox: a last one-letter word after a full box waits and goes to the top')
def print_text_box_last_char(o, x):
    def run(e):
        e.set('TextColumn', 1, 1)
        e.set('TextRow', 2, 1)                  # the last row of the box
        e.set('PrintSlowly', 0, 1)
        text = e.alloc(32)
        e.mem.w_block(text, b'abcdefghij a\0')  # the first word fills the row
        e.call('PrintTextBox', W(1), W(1), W(10), W(2), W(15), W(1), W(0), L(text),
               run=('IsPunctuation', 'StrLength'))
        last = e.called('PrintCharAt')[-1]
        return last.w(10) & 0xff, last.w(2), len(e.called('PressButtonToContinue'))
    r = both(o, x, run)
    check(r[0] == (ord('a'), 3, 0), 'orig: last char, row, waits %s (expected a on row 3, '
          'below the box, no wait)' % (r[0],))
    check(r[1] == (ord('a'), 1, 1), 'fixed: %s (expected a on row 1 after a wait)' % (r[1],))
    return 'orig row %d, fixed row %d' % (r[0][1], r[1][1])


@test('CommitModifyCharacter: a negative constitution bonus averaged with its sign')
def commit_modify_negative_con(o, x):
    def run(e):
        p = new_player(e, hp_max=10)
        e.setf(p, 'Player', 'level[5]', 1)      # CL_MAGE
        e.setf(p, 'Player', 'level[6]', 1)      # CL_THIEF
        e.set('CurrentPlayer', p, 4)
        e.call('CommitModifyCharacter', stubs={'ConHitPointBonus': 0xff})   # -1 per level
        return e.f(p, 'Player', 'hp_base')
    r = both(o, x, run)
    check(r[0] == (10 - 127) & 0xff, 'orig: hp_base %d (expected 10 - 127, the bug)' % r[0])
    check(r[1] == 11, 'fixed: hp_base %d (expected 10 + 1)' % r[1])
    return 'hp_base: orig %d, fixed %d' % tuple(r)


@test('AddCharacterMenu: a refused fourth ranger loses the "* " mark of the list')
def add_character_refused_mark(o, x):
    def run(e):
        new_gamevars(e, party_count=3)
        rangers = [new_player(e) for _ in range(3)]
        for pl in rangers:
            e.setf(pl, 'Player', 'level[4]', 1)  # CL_RANGER
        link_players(e, rangers)
        names = e.new('TextLine', text=b'BOB\0')
        files = e.new('TextLine', text=b'BOB.PC\0')
        added = e.alloc(16)
        e.mem.w_block(added, b'* BOB\0')
        record = new_player(e)
        answers = iter([0, 1])                   # ADD_CHOSEN, then ADD_EXIT

        def list_files(c):
            e.mem.w32(c.l(0), names)
            e.mem.w32(c.l(4), files)

        def list_menu(c):
            e.mem.w32(e.mem.r32(c.sp + 4 + 32), names)   # chosen: the line
            return next(answers)

        def pool_alloc(c):
            e.mem.w32(c.l(0), record)

        def load(c):
            e.setf(c.l(4), 'Player', 'level[4]', 1)       # another ranger

        e.call('AddCharacterMenu', regs={'D2': 0},
               stubs={'ChooseMenu': 0, 'ListCharacterFiles': list_files, 'ListMenu': list_menu,
                      'PoolAlloc': pool_alloc, 'MenuEntryAt': files, 'LoadCharacter': load,
                      'FormatText': added, 'IsNameInParty': 0})
        return bytes(e.block(names, 8)).split(b'\0')[0], len(e.called('AddToParty'))
    r = both(o, x, run)
    check(r[0] == (b'* BOB', 0), 'orig: line, added %s (expected "* BOB" left, none added)'
          % (r[0],))
    check(r[1] == (b'BOB', 0), 'fixed: %s (expected "BOB", none added)' % (r[1],))
    return 'orig %s, fixed %s' % (r[0][0], r[1][0])

@test('AdjustLevelHitPoints: the fixed points beyond the hit dice add to the rolls of the other classes')
def adjust_level_hp(o, x):
    def run(e):
        masks = e.block(e.addr('ClassMasks'), 7)
        dice_levels = e.block(e.addr('MaxHitDiceLevels'), 7)
        p = new_player(e, hp=20, hp_max=20, hp_base=20)
        e.setf(p, 'Player', 'level[%d]' % CL_FIGHTER, dice_levels[CL_FIGHTER] - 1)
        e.setf(p, 'Player', 'level[%d]' % CL_THIEF, dice_levels[CL_THIEF])   # beyond its dice
        e.call('AdjustLevelHitPoints', L(p), W(masks[CL_FIGHTER] | masks[CL_THIEF]), W(2), W(1),
               ret_size=0, stubs={'RollDice': 8, 'ConHpAdjustment': 0})
        return e.f(p, 'Player', 'hp_max'), e.f(p, 'Player', 'hp_base')
    r = both(o, x, run)
    check(r[0] == (21, 21), 'orig: hp_max, hp_base %s (expected 20 + 2 / 2: the roll lost)'
          % (r[0],))
    check(r[1] == (25, 25), 'fixed: %s (expected 20 + (8 + 2) / 2)' % (r[1],))
    return 'hp_max: orig %d, fixed %d' % (r[0][0], r[1][0])


@test('RobItems: the reduced chance of a heavy item does not stay for the following ones')
def rob_items_chance(o, x):
    def run(e):
        p = new_player(e)
        items = [new_item(e, weight=30), new_item(e, weight=1), new_item(e, weight=1)]
        link_items(e, items)
        e.setf(p, 'Player', 'items', items[0])
        e.call('RobItems', W(60), L(p), ret_size=0, stubs={'RollDice': 40})
        return [items.index(c.l(4)) for c in e.called('DestroyItem')]
    r = both(o, x, run)
    check(r[0] == [], 'orig: items taken %s (expected none: 60 - 50 for all)' % (r[0],))
    check(r[1] == [1, 2], 'fixed: items taken %s (expected the two light ones)' % (r[1],))
    return 'taken: orig %s, fixed %s' % tuple(r)


def format_to_stub(e):
    """FormatTo with the two formats of InputAmount: "%l" and "%s%c" """
    def fmt(c):
        f = cstr(e, c.l(4), 8)
        if f == '%l':
            v = c.l(8)
            t = str(v - (1 << 32) if v >> 31 else v)
        else:
            t = cstr(e, c.l(8), 16) + chr(c.w(12) & 0xff)
        e.mem.w_block(c.l(0), t.encode() + b'\0')
    return fmt


@test('InputAmount: a number above 65535 is limited to 65535, not cut to 16 bits')
def input_amount_word(o, x):
    def run(e, mx, typed):
        keys = iter([ord(k) for k in typed] + [0x0d])        # KEY_RETURN
        prompt = e.alloc(8)
        e.mem.w_block(prompt, b'HOW?\0')
        return e.call('InputAmount', L(mx), L(prompt), W(0), ret_size=2,
                      run=('ParseTrailingNumber', 'ParseTrailingNumberU', 'FindCharPtr',
                           'IsDigitChar'),
                      stubs={'ReadGameKey': lambda c: next(keys), 'FormatTo': format_to_stub(e)})
    big = both(o, x, lambda e: run(e, 70000, '70000'))
    small = both(o, x, lambda e: run(e, 70000, '60000'))
    low = both(o, x, lambda e: run(e, 500, '12'))
    check(big[0] == 70000 & 0xffff, 'orig: 70000 typed gives %d (expected 4464, the bug)' % big[0])
    check(big[1] == 65535, 'fixed: 70000 typed gives %d (expected 65535)' % big[1])
    check(small == [60000, 60000], '60000 typed: %s (expected 60000 for both)' % (small,))
    check(low == [12, 12], 'maximum 500, 12 typed: %s' % (low,))
    return '70000 typed: orig %d, fixed %d' % tuple(big)


@test('EclAddNpc: with a full party the control byte of the current member is unchanged')
def ecl_add_npc_full(o, x):
    def run(e, count):
        new_gamevars(e, party_count=count)
        p = new_player(e)
        e.set('CurrentPlayer', p, 4)
        ops = {1: 5, 2: 100}                          # monster 5, share 100
        e.call('EclAddNpc', ret_size=0, stubs={'EclEvalOperand': lambda c: ops[c.w(0)]})
        return e.f(p, 'Player', 'control')
    full = both(o, x, lambda e: run(e, 8))
    room = both(o, x, lambda e: run(e, 3))
    check(full[0] == 0xb2, 'full party, orig: control $%x (expected $B2, the bug)' % full[0])
    check(full[1] == 0, 'full party, fixed: control $%x (expected 0, unchanged)' % full[1])
    check(room == [0xb2, 0xb2], 'room in the party: %s (expected $B2 for both)'
          % [hex(v) for v in room])
    return 'full party: orig $%x, fixed $%x' % tuple(full)


@test('EclArithmetic: DIVIDE by 0 gives 0 instead of the 68000 exception')
def ecl_divide_zero(o, x):
    def run(e, b):
        new_gamevars(e)
        e.set('EclOpcode', 6, 1)                     # OP_DIVIDE
        ops = {1: 7, 2: b}
        try:
            e.call('EclArithmetic', ret_size=0, stubs={'EclEvalOperand': lambda c: ops[c.w(0)]})
        except Timeout as ex:
            return 'stopped (%s)' % ex.reason
        return [c.w(2) for c in e.called('EclWriteVar')]
    zero = both(o, x, lambda e: run(e, 0))
    two = both(o, x, lambda e: run(e, 2))
    check(isinstance(zero[0], str), 'orig: 7 / 0 gave %s (expected the exception)' % (zero[0],))
    check(zero[1] == [0], 'fixed: 7 / 0 wrote %s (expected 0)' % (zero[1],))
    check(two == [[3], [3]], '7 / 2: %s (expected 3 for both)' % (two,))
    return 'orig %s, fixed %s' % tuple(zero)


@test('EclAddExperience: a standing member with no class levels is skipped, not divided by 0')
def ecl_add_xp_no_levels(o, x):
    def run(e):
        new_gamevars(e, party_count=2)
        a, b = new_player(e), new_player(e)
        e.setf(b, 'Player', 'level[%d]' % CL_FIGHTER, 1)
        link_players(e, [a, b])
        e.set('CurrentPlayer', a, 4)
        ops = {1: 1, 2: 10}                           # every member, 10 * 100 points
        try:
            e.call('EclAddExperience', ret_size=0,
                   stubs={'EclEvalOperand': lambda c: ops[c.w(0)]})
        except Timeout as ex:
            return 'stopped (%s)' % ex.reason
        return e.f(a, 'Player', 'experience'), e.f(b, 'Player', 'experience')
    r = both(o, x, run)
    check(isinstance(r[0], str), 'orig: %s (expected the exception)' % (r[0],))
    check(r[1] == (0, 1000), 'fixed: experience %s (expected 0 and 1000)' % (r[1],))
    return 'orig %s, fixed %s' % tuple(r)

# ----------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('names', nargs='*')
    ap.add_argument('-v', action='store_true', help='print what each test saw')
    ap.add_argument('-b', action='store_true',
                    help='the original side is build/pod instead of orig/pod.exe')
    a = ap.parse_args()
    for p in (POD, POD_FIXED) + (() if a.b else (ORIG,)):
        if not os.path.exists(p):
            print('missing %s (make; make fixed)' % p)
            return 2
    pod = Emu(POD, 'pod')
    o = pod if a.b else Emu(ORIG, 'orig', symdata=pod)
    x = Emu(POD_FIXED, 'fixed')
    sel = [t for t in TESTS if not a.names or t[0] in a.names]
    unknown = set(a.names) - {t[0] for t in TESTS}
    if unknown:
        print('unknown tests: %s' % ' '.join(sorted(unknown)))
        return 2
    nfail = 0
    for name, desc, fn in sel:
        try:
            info = fn(o, x)
            print('PASS %-26s %s%s' % (name, desc, (' [%s]' % info) if (a.v and info) else ''))
        except (Fail, Timeout) as ex:
            nfail += 1
            print('FAIL %-26s %s: %s' % (name, desc, ex))
    if not a.names and a.v:
        print('\nnot testable here:')
        for nm, why in NOT_TESTABLE:
            print('  %-26s %s' % (nm, why))
    print('%d tests, %d failed' % (len(sel), nfail))
    return 1 if nfail else 0


if __name__ == '__main__':
    sys.exit(main())

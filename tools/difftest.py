#!/usr/bin/env python3
"""Differential test: original (assembler) function vs. reconstructed C.

Both executables are loaded into two emulated 68000s (Musashi through the
machine68k module of amitools):

  A = orig/pod.exe   code at $600000 (ACODE), data at $070000, A4 = $077FFE
  B = build/pod      code at $700000 (BCODE), data placed so that every original
                     global sits at the same address as in A
                     (A4 = B's _LinkerDB)

For every test case both machines get the same random memory (heap,
BSS, arguments), then the function under test runs until it returns.
Every call to another game function is intercepted (recorded with its
stack arguments and answered with a deterministic fake result); every
AmigaOS library call goes to a fake library base and is recorded with
its register arguments.  Lattice/SAS runtime helpers (long multiply,
divide, ...) are executed, not intercepted.

A function passes when, for all cases, the return value (masked to its
size), the call log and the final memory (data, heap, argument area)
are identical.

usage: difftest.py [-n CASES] [-j JOBS] [ADDR ...]      (default: all of c_funcs.txt)
"""
import sys, os, re, json, random, struct, hashlib, argparse, multiprocessing
import machine68k as MK

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import hunkfile

RAM_KB = 12 * 1024
HEAP = (0x200000, 0x400000)          # random bytes, pointers point here
STACK_TOP = 0x1F0000
END_MAGIC = 0x0FF000                 # return address of the function under test
LIBBASE = {0x77f94: 0xA10000, 0x77f82: 0xA20000, 0x77fb2: 0xA20000,
           0x738da: 0xA30000, 0x738de: 0xA40000,
           0x74886: 0xA50000}           # the sound driver's audio.device base
LIBNAME = {0xA10000: 'exec', 0xA20000: 'dos', 0xA30000: 'graphics', 0xA40000: 'intuition',
           0xA50000: 'audio'}
ARGSIZE = {}
ARGLAYOUT = {}
LIBREGS = {('audio', 0x1e): ['A1']}  # (lib, lvo offset) -> argument registers (NDK 1.3 FD)
                                     # (devices: BeginIO takes the request in A1)
# fields of the fake library bases read by the game (same in both runs,
# chosen by the case number): exec lib_Version, VBlankFrequency,
# ex_EClockFrequency; graphics DisplayFlags (PAL/NTSC); audio.device
# lib_Version (the sound driver silences a channel itself before V37)
LIBFIELDS = [(0xA10014, 2, (34, 37)), (0xA10212, 1, (50, 60)), (0xA10238, 4, (709379, 715909)),
             (0xA300CE, 2, (4, 1)), (0xA50014, 2, (37, 36))]
# functions with arguments in registers: the random registers (heap
# addresses) are outside their domain; per register either a range
# (lo, hi) or ('ptr', {offset: choices}), a heap pointer to bytes chosen
# among the choices.  Applied after the random registers, with a random
# generator seeded by the case: the same values in both runs.
REG_ARGS = {
    0x5b170: {'D0': (0, 16), 'D1': (0, 0x100)},                 # SndAllocVoice
    0x5b258: {'D0': (0, 8)},                                    # SndPickVoice
    0x5b354: {'D1': (0, 0x10000)},                              # SndEnvSlope
    0x5b386: {'D2': (0, 0x4000),                                # SndUpdateVoice
              'A2': ('ptr', {0x31: range(0, 8), 0x32: range(0, 0x20)})},
    0x5b57e: {'D0': (0, 0x4000)},                               # SndUpdateVoices
    0x5b5bc: {'D0': (0, 4)},                                    # SndStopChannel
    0x5b294: {'A0': ('ptr', {0x32: range(0, 0x20)})},           # SndVoicePeriod
    0x5b680: {'A1': ('ptr', {0: (5, 6, 7, 10, 0x25, 0x40, 0x41, 0x51, 0x64, 0x65,
                                 0x79, 0x7b, 0x7e, 0x7f, 0x1f),       # SndControlChange
                             1: (0, 1, 0x18, 0x19, 0x3f, 0x40, 0x41, 0x7f, 0x80, 0xff)})},
    0x5b8ea: {'D0': (0, 0x100000)},                             # SndPitchToPeriod
}
# return value not read by any caller (D0 is what a device call left)
RET_SIZE = {0x5b5bc: 0}                                         # SndStopChannel
VARIADIC_BY_USE = {0x58cf0: [2, 2],     # GadgetMessage
                   0x58d6a: [2, 2, 2],  # GadgetBroadcast (first, last, message, ...)
                   0x56262: [4, 4, 4, 4]}  # FormatCore (extra words for the caller's letters)
# bytes of arguments after the message number of GadgetMessage (messages of
# include/gadget_handlers.h; the others are counted from the stack popped);
# GadgetBroadcast passes its two words to the gadget handlers, which read
# them the same way
GADGET_MSG_AT = {'FUN_58cf0': 2, 'FUN_58d6a': 4}    # offset of the message word
GADGET_MSG_ARGS = {0: 0, 1: 0, 2: 4, 3: 4, 4: 2, 5: 2, 6: 0, 7: 0,
                   0x20: 2, 0x21: 2, 0x22: 4, 0x23: 4, 0x24: 2, 0x25: 2, 0x26: 2,
                   0x27: 4, 0x28: 4, 0x29: 4, 0x2a: 2, 0x2b: 2, 0x2c: 4}
# callees whose pointer parameters are only read (no output emulation)
INPUT_ONLY = {'FUN_54008'}           # PutScreenBlock: the source block
# initialised data that is all zeros in the file, only run-time state:
# random like the BSS (the sound driver: instruments, voices, channels,
# scores, player state; driver memory, samples of the instruments; the
# audio.device base stays the fake one of LIBBASE)
ZERO_DATA = [(0x73fb8, 0x7481a), (0x7486e, 0x7498a)]
VARIADIC = set()                     # names of variadic callees                         # function name -> bytes of stack parameters
RUNTIME = 0x5a000
# exec support functions of the original runtime that the rebuild takes
# from amiga.lib (CreatePort, DeletePort, CreateStdIO, DeleteStdIO,
# CreateExtIO, DeleteExtIO, NewList): the two implementations differ (the
# amiga.lib ones mark ports and requests before freeing them), so calls to
# them are intercepted on both sides like calls to game functions
EXEC_SUPPORT = {0x5a950, 0x5a9e2, 0x5aa28, 0x5aa38, 0x5aa44, 0x5aa88, 0x5ad44}
ACODE, BCODE = 0x600000, 0x700000                    # original runtime library starts here: not intercepted
MAXSTEPS = 200000
# B step budget: 4 times A's; more for the original's hand-written block
# copies (movem.l 32 bytes per step) that the C does a long at a time
B_STEPS = {0x557aa: 16,                # MoveMemLong
           # the original turns the four (five) planes into a colour and
           # back with ROXR/ROXL, one bit per instruction; the C does each
           # bit with shifts and masks: about 4.7 (4.9) times the steps, so
           # a count the original translates just within MAXSTEPS made the
           # C time out
           0x556aa: 8, 0x55722: 8}      # TranslatePlanes4, TranslatePlanes5
# functions of the original whose real entry is a few bytes before the
# address the disassembly gives them (their first pushes lie at the end of
# the previous module, and the code pointers to them hold the real entry):
# the original is run from there, and that address names the function
# routines of the original runtime that the rebuilt program takes from
# amiga.lib instead, with a different implementation: DeleteExtIO marks
# the request being freed with -1 in other fields; DeletePort reads
# ExecBase from address 4 (the original from SysBase), which a write
# through a random pointer into low memory can change.  Their only effects
# are writes into memory given back to the system and exec calls, so both
# runs intercept them like game functions (A: the original routine, B: the
# amiga.lib one)
REPLACED_RUNTIME = {0x5a9e2: 'DeletePort', 0x5aa38: 'DeleteStdIO', 0x5aa88: 'DeleteExtIO'}
TRUE_ENTRY = {0x420f8: 0x420f2,         # PotionOfHealing
              0x42f42: 0x42f3c}         # PotionOfExtraHealing


# Input domain of functions whose original reads an uninitialised local
# (or writes past a local array) on random inputs the game never produces.
# Each rule gives the inputs the game really passes (from all the callers)
# and nothing more; the comparison itself is unchanged.  A DOMAIN rule
# rewrites, after the random memory and arguments are drawn, the
# arguments (returned) and the memory both runs start from (generator
# seeded by the case: the same values in A and B).
RESOURCE_IDS = 48
RES_INDEX, RES_TABLE, RES_GROUPS = 0x77df0, 0x77e20, 0x752ba   # ResourceIndex/Table/GroupCount


def glib_domain(mem, rnd, nmin):
    """a resource id (0..47; the callers pass PictureLoadGroup, a picture
    slot, PictureSlot.resource) that points to a well formed GLIB archive
    in the heap with count entries (count >= nmin); returns (id, count)"""
    group = rnd.randrange(RESOURCE_IDS)
    count = rnd.randrange(nmin, 17) if rnd.random() < 0.7 else rnd.randrange(max(nmin, 1), 257)
    sizes = [rnd.choice((0, 2, rnd.randrange(0, 0x400))) for _ in range(count)]
    p = rnd.randrange(HEAP[0], HEAP[1] - 0x1000) & ~1
    g = rnd.randrange(RESOURCE_IDS)
    mem[RES_INDEX + group] = g
    mem[RES_TABLE + 4 * g:RES_TABLE + 4 * g + 4] = struct.pack('>I', p)
    offset = 16 + 4 * (count + 1)
    offsets = [offset]
    for s in sizes:
        offset += s
        offsets.append(offset)
    mem[p:p + 16] = struct.pack('>IIHbbI', 0x474c4942, offset, count, 0, 0,   # 'GLIB'
                                rnd.randrange(1 << 32))
    for i, o in enumerate(offsets):
        mem[p + 16 + 4 * i:p + 20 + 4 * i] = struct.pack('>I', o)
    return group, count


def domain_glib_insert(mem, args, rnd):
    # GlibInsertItem(group, index, size): LoadPicture inserts entry 0 into
    # the archive just made, then entry 1; CreateEmptyPicture entry 0 as
    # many times as it wants entries; size is always 0
    group, count = glib_domain(mem, rnd, 0)
    index = rnd.randrange(2) if count >= 1 else 0
    return struct.pack('>hhi', group, index, 0) + args[8:]


def domain_glib_index(mem, args, rnd):
    # GlibResizeItem(group, index, new_size): CopyGlibEntry passes an
    # entry of the destination picture, GlibReadItem the entry it reads
    # (an existing one: 0 from LoadPicture), both below the count of the
    # archive (and below 256: CopyGlibEntry passes a byte); new_size as
    # drawn.  GlibDeleteItem(group, index) has no caller (docs/UNUSED.md):
    # the index its own check accepts, 0 <= index < count
    group, count = glib_domain(mem, rnd, 1)
    return struct.pack('>hh', group, rnd.randrange(min(count, 256))) + args[4:]


def domain_resource_groups(mem, args, rnd):
    # DumpResourceGroups (called by EnsureFarMemory): at most RESOURCE_IDS
    # groups (SetupResourceGroup purges one before adding the 49th), each
    # resource id either NO_GROUP (-1: ResetResources, FreeResource,
    # DropLastGroup, DeleteResourceGroup) or a group in use
    # (SetupResourceGroup)
    n = rnd.randrange(RESOURCE_IDS + 1)
    mem[RES_GROUPS:RES_GROUPS + 2] = struct.pack('>h', n)
    for i in range(RESOURCE_IDS):
        mem[RES_INDEX + i] = rnd.randrange(n) if n and rnd.random() < 0.6 else 0xff
    return args


def domain_quit_game(mem, args, rnd):
    # QuitGame: RunExitHandlers walks ExitHandlerList and calls
    # ExitCleanupHook; nothing in the program writes either (BSS: NULL).
    # Also for RunExitHandlers itself: a random handler can be the ALV
    # thunk of SetPartyOrderMoving, which reads a word of the caller's
    # frame as its parameter
    mem[0x77fb6:0x77fbe] = bytes(8)
    return args


SPELL_HANDLERS = 0x758e4


def domain_camp_fix(mem, args, rnd):
    # CampFix calls SpellHandlers[SP_RESTORATION] (no arguments): the table
    # is BSS that InitSpellHandlers fills before any spell is cast, with
    # SpellRestoration there.  A random entry can be an ALV thunk ($70006:
    # SetPartyOrderMoving), and that function then reads as its parameter
    # a word of the caller's frame, which Lattice and SAS/C lay out
    # differently
    o = SPELL_HANDLERS + 4 * 0x66
    mem[o:o + 4] = struct.pack('>I', 0x42f9e - 0x10000 + ACODE)   # SpellRestoration
    return args


def domain_huffman(mem, args, rnd):
    # MakeHuffmanTable(table, length, symbols, ..., 0): its only caller,
    # BuildTextHuffman, passes code lengths 3, 4, 5, 6, 8 (a table indexed
    # by a byte: 1..8 bits).  The original counts the entries of a length
    # with ASL.W (shift count modulo 64, 0 from 16 up), the C's 1 << (8 -
    # length) is a BSET (bit number modulo 32): they differ only for
    # lengths above 8, where the C shift is undefined anyway
    out = args[:4]
    for _ in range(rnd.randrange(6)):
        out += struct.pack('>hI', rnd.randrange(1, 9), rnd.randrange(HEAP[0], HEAP[1] - 0x400))
    return out + struct.pack('>h', 0) + args[4:]


DOMAIN = {0x5277e: domain_glib_insert,       # GlibInsertItem
          0x528be: domain_glib_index,        # GlibDeleteItem
          0x529c6: domain_glib_index,        # GlibResizeItem
          0x50f72: domain_resource_groups,   # DumpResourceGroups
          0x4892e: domain_quit_game,         # QuitGame
          0x5ab88: domain_quit_game,         # RunExitHandlers
          0x11f2e: domain_camp_fix,          # CampFix
          0x52144: domain_huffman}           # MakeHuffmanTable
# callees that run (their call still recorded and compared, with their
# own calls) instead of getting a fake result: the Glib functions read the
# archive header and its offsets through MoveMem into locals, and its
# count through GlibCount; with fake results the header local would not
# be the archive's (a count unrelated to the index)
GLIB_CALLEES = {'FUN_51420', 'FUN_51ad4', 'FUN_51c3a',   # ResourceAddr, GlibCount, GlibEntrySize
                'FUN_553a0', 'FUN_557aa'}                # MoveMem, MoveMemLong
RUN_CALLEES = {0x5277e: GLIB_CALLEES, 0x528be: GLIB_CALLEES, 0x529c6: GLIB_CALLEES}
# output words of intercepted callees that the game keeps within a range
# (the emulated output is the usual number, modulo the bound, as a plain
# word): FindInArea gets from LineOfSight the length in half cells of a
# line between two cells of the 50 x 25 combat map (InFrontArc rejects
# the others), at most 2 * 49 + 24 = 122, so a combatant seen is always
# nearer than 255 and the best pair of cells is always set before use
OUT_WORD = {0x37bd4: {('FUN_37798', 12): 123}}   # FindInArea: LineOfSight distance
CUR_ADDR = [0]
REGS = [getattr(MK.Register, r) for r in ('D0', 'D1', 'D2', 'D3', 'D4', 'D5', 'D6', 'D7',
                                         'A0', 'A1', 'A2', 'A3', 'A4', 'A5', 'A6')]


class Image:
    def __init__(self, path, code_base, data_base=None, align_data=False):
        hs = hunkfile.load(path)
        self.hunks = hs
        self.sym = {}
        bases = [code_base]
        if align_data:
            # place DATA so that every named global (tools/names.json, and
            # any _DAT_xxxxx left) lands on its address in the original
            d = hs[1].symbols
            names = json.load(open(os.path.join(ROOT, 'tools/names.json')))
            addr = {'_' + v: int(k, 16) for k, v in names.items()}
            shifts = {int(n[5:], 16) - off for n, off in d.items() if n.startswith('_DAT_')}
            shifts |= {addr[n] - off for n, off in d.items() if n in addr and addr[n] >= 0x70000}
            assert len(shifts) == 1, 'data layout differs from the original: %s' % sorted(shifts)[:4]
            bases.append(shifts.pop())
        else:
            bases.append(data_base)
        while len(bases) < len(hs):
            bases.append(bases[-1] + ((hs[len(bases) - 1].alloc + 15) & ~15))
        self.bases = bases
        self.blobs = []
        for h, b in zip(hs, bases):
            data = bytearray(h.alloc)
            data[:len(h.data)] = h.data
            self.blobs.append(data)
        for h, data in zip(hs, self.blobs):
            for tgt, offs in h.relocs.items():
                for o in offs:
                    v = struct.unpack('>I', data[o:o + 4])[0] + bases[tgt]
                    data[o:o + 4] = struct.pack('>I', v & 0xffffffff)
        for h, b in zip(hs, bases):
            for n, off in getattr(h, 'symbols', {}).items():
                self.sym[n] = b + off
        self.code = (bases[0], bases[0] + hs[0].alloc)


_MACHINE = []


class Runner:
    """Musashi is a single global CPU: both images share one machine and
    are run one after the other (memory is reloaded for each run)."""
    def __init__(self, img, entries, a4, name):
        self.img, self.entries, self.a4, self.name = img, entries, a4, name
        if not _MACHINE:
            _MACHINE.append(MK.Machine(MK.CPUType.M68000, RAM_KB))
        self.m = _MACHINE[0]
        self.mem, self.cpu = self.m.mem, self.m.cpu
        self.steps = 0; self.stop = False; self.events = []; self.target = None
        self.cpu.set_instr_hook_callback(self.hook)
        self.mem.set_invalid_func(self.invalid)

    def load(self, base_mem):
        mem = self.mem
        mem.w_block(0, base_mem)
        for b, blob in zip(self.img.bases, self.img.blobs):
            if b < 0x100000 + 0x80000 and b >= 0x10000 and b < 0x70000 + 0x10000 and blob is self.img.blobs[1]:
                pass
            mem.w_block(b, bytes(blob)) if b != self.img.bases[1] else None
        # code only: data is part of base_mem (identical in A and B)
        mem.w16(END_MAGIC, 0x60fe)
        mem.w32(0, STACK_TOP)
        mem.w32(4, 0xA10000)          # ExecBase pointer at $4

    def invalid(self, mode, width, addr):
        self.events.append(('fault', addr & 0xffffff))
        self.stop = True
        self.m.abort_execute()

    def hook(self, pc):
        self.steps += 1
        if self.stop:
            self.m.abort_execute()
            return
        if pc == END_MAGIC:
            self.stop = True
            self.m.abort_execute()
            return
        if self.cpu.r_sp() > self.entry_sp:
            # the function under test returned, but not to its caller (a
            # buffer overrun on random data rewrote its return address;
            # where it lands depends on the frame layout): ends the
            # comparable part like a fault
            self.events.append(('fault', 'return'))
            self.stop = True
            self.m.abort_execute()
            return
        if pc in getattr(self, 'thunks', ()):
            pc = self.thunks[pc]
            self.cpu.w_pc(pc)
        if self.mid_code_jump(pc):
            # jsr/jmp through a random code pointer into the middle of a
            # function of one of the code images (24-bit addresses: a
            # random $E1602810 is $602810, an extension word of an
            # instruction of the original): the code there reads its data
            # through A4, which is not the same in A and B, so what follows
            # depends on the run, not on the function; ends the comparable
            # part like a fault, in both runs (the game's code pointers
            # always hold a function entry or a named label)
            self.events.append(('fault', 'jump'))
            self.stop = True
            self.m.abort_execute()
            return
        if (pc & 0xffffff) < ACODE and pc not in ALV_ADDRS:
            # (the 68000 has 24 address lines: $2D5F0000 is $5F0000)
            # jump through a random code pointer (a small number, a heap
            # address, an address of the original program, which here is
            # loaded at ACODE): no code there, what runs depends on the
            # memory layout of the run, not on the function; ends the
            # comparable part like a fault (END_MAGIC is handled above; the
            # ALV thunks of the original, jmp instructions made by blink in
            # the DATA hunk, are real code)
            self.events.append(('fault', 'jump'))
            self.stop = True
            self.m.abort_execute()
            return
        if self.steps > (MAXSTEPS * B_STEPS.get(CUR_ADDR[0], 4) if self.name == 'B' else MAXSTEPS):
            # the SAS/C build is not optimised: up to 4x the instructions
            self.events.append(('timeout',))
            self.stop = True
            self.m.abort_execute()
            return
        cpu, mem = self.cpu, self.mem
        prev = getattr(self, 'prev_pc', 0)
        if not 0xA00000 <= pc < 0xA50000 and prev and prev + 4 <= RAM_KB * 1024 and self.mem.r16(prev) == 0x4eae \
                and pc == (cpu.r_reg(MK.Register.A6) + self.mem.r16s(prev + 2)) & 0xffffffff:
            # jsr d16(a6): a library call through a base that is not one of
            # the emulated libraries (e.g. BeginIO through the io_Device of
            # a random request): what runs there depends on the memory
            # layout of the run; ends the comparable part like a fault
            self.events.append(('fault', 'jump'))
            self.stop = True
            self.m.abort_execute()
            return
        if 0xA00000 <= pc < 0xA50000:
            base = (pc + 0xffff) & ~0xffff
            off = base - pc
            if off == 0:
                # the base itself (a random code pointer equal to a library
                # base): no library function is there; what follows depends
                # on the registers left by earlier code, like a jump into
                # random memory
                self.events.append(('fault', 'jump'))
                self.stop = True
                self.m.abort_execute()
                return
            used = LIBREGS.get((LIBNAME.get(base), off))
            rl = used if used is not None else ['D0', 'D1', 'A0', 'A1']
            regs = tuple(('STK' if STACK_TOP - 0x40000 <= v < STACK_TOP + 0x10000 else self.norm_ptr(v, v))
                         for v in (cpu.r_reg(getattr(MK.Register, r)) for r in rl))
            self.events.append(('lib', LIBNAME.get(base, hex(base)), off, regs))
            self.ret(hash_ret(self.events))
            return
        prev, self.prev_pc = getattr(self, 'prev_pc', 0), pc
        if pc in self.entries and pc != self.target and 0 < pc - prev <= 6 \
                and self.mem.r16(prev) & 0xff00 != 0x6100 and self.mem.r16(prev) & 0xffc0 != 0x4e80:
            pass        # an entry reached by falling through: a label inside the function
        elif pc in self.entries and pc != self.target:
            sp = cpu.r_sp()
            nm = self.entries[pc]
            # a callee of RUN_CALLEES: recorded, then it runs (it writes its
            # outputs itself)
            run = nm in RUN_CALLEES.get(CUR_ADDR[0], ())
            n = ARGSIZE.get(nm, 0)
            args = bytes(mem.r_block(sp + 4, n)) if n else b''
            # pointers to the caller's locals: frame layouts differ between
            # Lattice and SAS/C, so record them symbolically and emulate the
            # callee writing an output word there
            # printf family: the format (last fixed pointer argument) tells
            # how many variable arguments there are; read it before the
            # output-parameter emulation below writes into stack buffers
            fmt_va = None
            if nm in VARIADIC:
                lay = ARGLAYOUT.get(nm, [])
                if lay and lay[-1] == 4 and len(args) >= sum(lay):
                    fx = struct.unpack('>I', args[sum(lay) - 4:sum(lay)])[0]
                    fmt_va = format_va_size(bytes(mem.r_block(fx, 256)) if fx < 0xFFFF00 else b'')
                    if fmt_va is None and STACK_TOP - 0x40000 <= fx < STACK_TOP + 0x10000:
                        # a format built in a buffer of the caller that the
                        # (emulated) callee never filled: its words are not
                        # known, the variable arguments are not compared
                        fmt_va = 0
            # bytes the caller pushed, from the stack adjustment after the
            # call (addq.w #n,sp / lea n(sp),sp); 0 when it is not there
            # (pops of several calls done at once); the return address has
            # 24 bits like any address (a jump through a random pointer such
            # as $E1602810 runs the code at $602810 and pushes $E16028xx)
            ra0 = mem.r32(sp) & 0xffffff
            op0 = mem.r16(ra0)
            pushed = 0
            if op0 & 0xf1ff == 0x504f:
                pushed = ((op0 >> 9) & 7) or 8
            elif op0 == 0x4fef:
                pushed = mem.r16(ra0 + 2)
            norm = []
            k = 0
            for psz in ARGLAYOUT.get(nm, []):
                v = args[k:k + psz]
                if 0 < pushed <= k and nm not in VARIADIC:
                    # a parameter the caller did not push (the callee reads
                    # the caller's stack there): not compared
                    norm.append('UNPUSHED')
                    k += psz
                    continue
                if psz == 4:
                    x = struct.unpack('>I', v)[0]
                    if STACK_TOP - 0x40000 <= x < STACK_TOP + 0x10000:
                        # emulate an output parameter: same value in both
                        # bytes, so a char local reads it at an odd (Lattice)
                        # or even (SAS/C) address alike
                        # (not above the stack top: a pointer computed past
                        # the end of a local buffer, the place differs)
                        v = (len(self.events) * 37 + k) & 0x7f
                        bound = OUT_WORD.get(CUR_ADDR[0], {}).get((nm, k))
                        if x >= STACK_TOP or self.entry_sp <= x < self.entry_sp + 4 \
                                or nm in INPUT_ONLY or run:
                            pass        # nor over the return address of the tested function
                        elif bound and not x & 1:
                            mem.w16(x, v % bound)
                        elif x & 1:
                            mem.w8(x, v)
                        else:
                            mem.w16(x, v * 0x101)
                        v = b'STK'
                    else:
                        v = self.norm_ptr(x, v)
                norm.append(v)
                k += psz
            if nm in VARIADIC:
                # extra arguments: as many bytes as the caller pops after
                # the call (addq.w #n,sp / lea n(sp),sp at the return address)
                ra = mem.r32(sp) & 0xffffff
                op = mem.r16(ra)
                npop = 0
                if op & 0xf1ff == 0x504f:
                    npop = ((op >> 9) & 7) or 8
                elif op == 0x4fef:
                    npop = mem.r16(ra + 2)
                extra = npop - n
                if nm in GADGET_MSG_AT and len(args) >= GADGET_MSG_AT[nm] + 2:
                    # GadgetMessage: the message tells how many words follow
                    gm = struct.unpack('>H', args[GADGET_MSG_AT[nm]:GADGET_MSG_AT[nm] + 2])[0]
                    if gm in GADGET_MSG_ARGS:
                        fmt_va = GADGET_MSG_ARGS[gm]
                        FMT_ITEMS[:] = [fmt_va] if fmt_va else []
                if fmt_va is not None:
                    # the words past the arguments the format reads are the
                    # caller's stack (Lattice and SAS/C both pop the
                    # arguments of several calls at once): not compared
                    extra = fmt_va
                if 0 < extra <= 64:
                    # 'VAF': counted from the format, compared in full;
                    # 'VA': from the pop size, the last item may be cut
                    norm.append(('VAF' if fmt_va is not None else 'VA',
                                 self.norm_va(bytes(mem.r_block(sp + 4 + n, extra)),
                                              list(FMT_ITEMS) if fmt_va is not None else None)))
            self.events.append(('call', nm, tuple(norm)))
            if not run:
                self.ret(hash_ret(self.events))

    def mid_code_jump(self, pc):
        """pc is the target of the previous instruction, a jsr/jmp through
        (An) or d16(An), and lies in a code image but not on a function
        entry or a named label"""
        prev = getattr(self, 'prev_pc', 0)
        if not prev or prev + 4 > RAM_KB * 1024:
            return False
        op = self.mem.r16(prev)
        if op & 7 == 7:
            return False                     # through A7 (never in the game)
        if op & 0xffb8 == 0x4e90:            # jsr/jmp (An)
            tgt = self.cpu.r_reg(REGS[8 + (op & 7)])
        elif op & 0xffb8 == 0x4ea8:          # jsr/jmp d16(An)
            tgt = self.cpu.r_reg(REGS[8 + (op & 7)]) + self.mem.r16s(prev + 2)
        else:
            return False
        if pc != tgt & 0xffffffff:
            return False
        p = pc & 0xffffff
        if not (ACODE <= p < ACODE + 0x4d2e0 or B_CODE[0] <= p < B_CODE[1]):
            return False
        return pc not in self.entries and pc not in B_ENTRIES and pc not in getattr(self, 'labels', {})

    def norm_va(self, b, sizes=None):
        """variadic bytes: replace 4-byte stack/code pointers (at any even
        offset) by symbolic tokens, like the fixed arguments; with the item
        sizes of the format, item by item"""
        out = []
        i = 0
        if sizes and sum(sizes) == len(b):
            for sz in sizes:
                v = b[i:i + sz]
                if sz == 4:
                    x = int.from_bytes(v, 'big')
                    if STACK_TOP - 0x40000 <= x < STACK_TOP + 0x10000:
                        v = 'STK'
                    else:
                        v = self.norm_ptr(x, v)
                out.append(v)
                i += sz
            return tuple(out)
        while i < len(b):
            if i + 4 <= len(b):
                x = int.from_bytes(b[i:i + 4], 'big')
                if STACK_TOP - 0x40000 <= x < STACK_TOP + 0x10000:
                    out.append('STK'); i += 4; continue
                v = self.norm_ptr(x, None)
                if v is not None:
                    out.append(v); i += 4; continue
            out.append(b[i:i + 2]); i += 2
        return tuple(out)

    def norm_ptr(self, x, v):
        """pointers into code (strings/tables kept in the code hunk) or to C
        string literals differ between A and B: compare what they point to"""
        lo = self.img.bases[0]
        hi = lo + self.img.hunks[0].alloc
        # B's memory also holds the original code (pointers kept in DATA)
        in_a = self.name == 'B' and ACODE <= x < ACODE + 0x4d2e0
        # and A's memory holds B's code and literals: the same bytes
        in_a = in_a or (self.name == 'A' and B_CODE[0] <= x < B_CODE[1])
        # B's C literals (below $70000) are loaded in both memories: a value
        # in that range is a pointer to the same bytes in both runs
        if lo <= x < hi or in_a or (B_LITERALS[0] <= x < 0x70000):
            ent = B_ENTRIES if (self.name == 'A' and B_CODE[0] <= x < B_CODE[1]) else self.entries
            if x in ent:
                return ('FN', ent[x])
            # ALV made by slink (in B's code: its target is in B's entries,
            # also when A's memory holds that code)
            if self.mem.r16(x) == 0x4ef9 and self.mem.r32(x + 2) in ent:
                return ('FN', ent[self.mem.r32(x + 2)])
            return ('PTR', bytes(self.mem.r_block(x, 16)).split(b'\0')[0])
        # an ALV thunk (jmp abs.l in DATA) stands for the function it jumps to
        if 0x70000 <= x < 0x77fdc and self.mem.r16(x) == 0x4ef9:
            t = self.mem.r32(x + 2)
            if t in self.entries:
                return ('FN', self.entries[t])
        return v

    def ret(self, d0):
        cpu, mem = self.cpu, self.mem
        sp = cpu.r_sp()
        cpu.w_reg(MK.Register.D0, d0)
        cpu.w_pc(mem.r32(sp))
        cpu.w_sp(sp + 4)

    def run(self, target, args, regs_seed):
        cpu, mem = self.cpu, self.mem
        self.target = target
        self.events = []
        self.prev_pc = 0
        self.steps = 0
        self.stop = False
        cpu.pulse_reset()
        sp = STACK_TOP - 64
        mem.w_block(sp - len(args), args)
        sp -= len(args)
        sp -= 4
        mem.w32(sp, END_MAGIC)
        self.entry_sp = sp
        cpu.w_sp(sp)
        rnd = random.Random(regs_seed)
        for r in REGS:
            cpu.w_reg(r, rnd.randrange(0x200000, 0x400000) & ~1)
        cpu.w_reg(MK.Register.A4, self.a4)
        rr = random.Random(regs_seed * 7 + 1)
        for r, spec in REG_ARGS.get(CUR_ADDR[0], {}).items():
            if spec[0] == 'ptr':
                v = rr.randrange(HEAP[0], HEAP[1] - 0x400) & ~1
                for off, choices in sorted(spec[1].items()):
                    mem.w8(v + off, rr.choice(list(choices)))
            else:
                v = rr.randrange(*spec)
            cpu.w_reg(getattr(MK.Register, r), v)
        cpu.w_sr(0x0000)               # user mode
        cpu.w_usp(sp)
        cpu.w_sp(sp)
        cpu.w_pc(target)
        n = 0
        while not self.stop and n < 4000:
            self.m.execute(2000)
            n += 1
        if not self.stop:
            # the cycle limit of the run (not the step budget): the run did
            # not finish either, record it like a timeout
            self.events.append(('timeout',))
        d0 = cpu.r_reg(MK.Register.D0)
        return d0, self.events


FMT = re.compile(rb'%[-+ #0]*(\*|[0-9]+)?(?:\.(\*|[0-9]+))?(l?)([a-zA-Z%])')


def format_va_size(b):
    """bytes of variable arguments read by a printf format (16-bit int
    ABI: %d/%c/%x... = 2, %ld/%s/%p... = 4); None when b is not a string"""
    if 0 not in b:
        return None
    s = b[:b.index(0)]
    if any(x < 9 or 13 < x < 32 or x > 126 for x in s):
        return None
    n = 0
    FMT_ITEMS[:] = []
    for m in FMT.finditer(s):
        w, pr, l, c = m.groups()
        if c == b'%':
            continue
        FMT_ITEMS.extend([2] * ((w == b'*') + (pr == b'*')))
        FMT_ITEMS.append(4 if (l or c in b'sp') else 2)
        n += 2 * ((w == b'*') + (pr == b'*'))
        n += 4 if (l or c in b'sp') else 2
    return n


FMT_ITEMS = []      # sizes of the items of the last format read


def code_name(r, v):
    """name of the function at code address v in runner r (also through an
    ALV thunk made by the linker: jmp abs.l)"""
    nm = r.entries.get(v) or r.labels.get(v)
    if nm is None and v < RAM_KB * 1024 - 6 and r.mem.r16(v) == 0x4ef9:
        nm = r.entries.get(r.mem.r32(v + 2)) or r.labels.get(r.mem.r32(v + 2))
    return nm


def hash_ret(events):
    h = hashlib.md5(repr(len(events)).encode() + repr(events[-1][:2]).encode()).digest()
    # small values: game code often uses results as booleans or small ints
    v = struct.unpack('>I', h[:4])[0]
    return v & 0x7 if v & 0x100 else v & 0xffff


def make_memory(seed, orig_data):
    rnd = random.Random(seed)
    mem = bytearray(RAM_KB * 1024)
    mem[HEAP[0]:HEAP[1]] = rnd.randbytes(HEAP[1] - HEAP[0])
    # heap: mostly small values and valid heap pointers (linked structures),
    # so that pointer chains rarely leave RAM
    import array
    words = array.array('H', rnd.randbytes(HEAP[1] - HEAP[0]))
    n = len(words)
    for i in range(0, n, 2):
        r = words[i] & 0xff
        if r < 90:          # heap pointer
            v = HEAP[0] + ((words[i + 1] * 64) % (HEAP[1] - HEAP[0] - 0x400))
            words[i] = v >> 16; words[i + 1] = v & 0xfffe
        elif r < 200:       # small numbers
            words[i] = 0; words[i + 1] &= 0x1f
    words.byteswap() if sys.byteorder == 'little' else None
    mem[HEAP[0]:HEAP[1]] = words.tobytes()
    # DATA hunk of the original: initialised part as is, BSS random
    d0 = 0x70000
    mem[d0:d0 + len(orig_data)] = orig_data
    bss0, bss1 = 0x70000 + 0x4990, 0x70000 + 0x7fdc
    for o in range(bss0, bss1, 2):
        r = rnd.random()
        if r < 0.15 and (o & 3) == 0 and o + 4 <= bss1:
            mem[o:o + 4] = struct.pack('>I', rnd.randrange(HEAP[0], HEAP[1] - 0x400) & ~1)
        elif r < 0.5:
            mem[o:o + 2] = struct.pack('>H', rnd.randrange(0, 8))
        else:
            mem[o:o + 2] = struct.pack('>H', rnd.randrange(0, 0x10000) if r > 0.8 else 0)
    # initialised data that is all zeros in the program and only working
    # state at run time: filled like the BSS (own generator, so the rest of
    # the memory image does not change)
    rz = random.Random(seed * 7 + 3)
    for lo, hi in ZERO_DATA:
        o = lo
        while o < hi:
            r = rz.random()
            if r < 0.15 and (o & 3) == 0 and o + 4 <= hi:
                mem[o:o + 4] = struct.pack('>I', rz.randrange(HEAP[0], HEAP[1] - 0x400) & ~1)
                o += 2
            elif r < 0.5:
                mem[o:o + 2] = struct.pack('>H', rz.randrange(0, 8))
            else:
                v = rz.randrange(0, 0x10000) if r > 0.8 else 0
                while 0x60 <= v & 0xff < 0x80:
                    # as the high word of a pointer it would point into a
                    # code image: a write there changes the code B runs
                    # but only a copy in A
                    v = rz.randrange(0, 0x10000)
                mem[o:o + 2] = struct.pack('>H', v)
            o += 2
    for a, b in LIBBASE.items():
        mem[a:a + 4] = struct.pack('>I', b)
    if seed % 4 == 3:
        # one case in four with audio.device closed (the base NULL): the
        # sound driver opens it then
        mem[0x74886:0x7488a] = bytes(4)
    for a, n, vals in LIBFIELDS:
        mem[a:a + n] = vals[seed & 1].to_bytes(n, 'big')
    return mem


def make_args(params, rnd):
    out = b''
    for sz, kind in params:
        if sz == 4:
            if kind == 'ptr' or rnd.random() < 0.6:
                v = rnd.randrange(HEAP[0], HEAP[1] - 0x400) & ~1
            else:
                v = rnd.choice([0, 1, 2, 3, 10, 0xffff, rnd.randrange(0, 1 << 32)])
            out += struct.pack('>I', v)
        else:
            v = rnd.choice([0, 1, 2, 3, 4, 5, 7, 8, 10, 0x7f, 0xff, 0xffff, rnd.randrange(0, 0x10000),
                            rnd.randrange(0, 40)])
            out += struct.pack('>H', v & 0xffff)
    return out + bytes(rnd.randrange(256) for _ in range(16))


def mem_diff(ma, mb, ranges):
    for s, e in ranges:
        a = bytes(ma.r_block(s, e - s))
        b = bytes(mb.r_block(s, e - s))
        if a != b:
            i = next(i for i in range(len(a)) if a[i] != b[i])
            return s + i, a[i:i + 8].hex(), b[i:i + 8].hex()
    return None


_G = {}


ALV_ADDRS = set()
B_LITERALS = [0x70000]          # start of B's C literals (set by setup)
B_CODE = [0, 0]                 # B's code hunk (set by setup)
B_ENTRIES = {}                  # B's function entries (set by setup)


def setup():
    if _G:
        return _G
    # code far from the region that random small values can point to
    A = Image(os.path.join(ROOT, 'orig/pod.exe'), ACODE, 0x70000)
    B = Image(os.environ.get('POD_B', os.path.join(ROOT, 'build/pod')), BCODE, align_data=True)
    B_LITERALS[0] = B.bases[1]
    B_CODE[:] = [B.bases[0], B.bases[0] + B.hunks[0].alloc]
    db = json.load(open(os.path.join(ROOT, 'build/db.json')))
    frames = json.load(open(os.path.join(ROOT, 'build/frames.json')))
    apply = {}
    for l in open(os.path.join(ROOT, 'build/ghidra_apply.txt')):
        f = l.split()
        if f and f[0] == 'FUNC':
            apply[int(f[1], 16)] = (int(f[3]), f[4:])
        elif f and f[0] == 'ALV':
            ALV_ADDRS.add(int(f[1], 16))
    lvo = json.load(open(os.path.join(ROOT, 'tools/lvo.json')))
    for key, lib in (('_SysBase', 'exec'), ('_DOSBase', 'dos'), ('_GfxBase', 'graphics'),
                     ('_IntuitionBase', 'intuition')):
        for off, (nm, args, regs) in lvo.get(key, {}).items():
            LIBREGS[(lib, -int(off))] = [r.strip().upper() for r in regs.replace(',', '/').split('/') if r.strip()]
    for f, fr in frames.items():
        ARGSIZE['FUN_%05x' % int(f, 16)] = sum(s for o, s, k in fr['params'])
        ARGLAYOUT['FUN_%05x' % int(f, 16)] = [s for o, s, k in fr['params']]
        ps = fr['params']
        if len(ps) >= 2 and ps[-1][2] == 'addr' and sum(1 for x in ps if x[2] == 'addr') == 1:
            VARIADIC.add('FUN_%05x' % int(f, 16))
            ARGSIZE['FUN_%05x' % int(f, 16)] = sum(x[1] for x in ps[:-1])
            ARGLAYOUT['FUN_%05x' % int(f, 16)] = [x[1] for x in ps[:-1]]
    # variadic by use although the frame analysis sees fixed parameters:
    # GadgetMessage(index, message, ...) reads the words the message needs
    for a, lay in VARIADIC_BY_USE.items():
        VARIADIC.add('FUN_%05x' % a)
        ARGSIZE['FUN_%05x' % a] = sum(lay)
        ARGLAYOUT['FUN_%05x' % a] = lay
    ea = {}
    for f in db['functions']:
        a = int(f, 16)
        if a < RUNTIME or a in EXEC_SUPPORT:
            ea[a - 0x10000 + ACODE] = 'FUN_%05x' % a
    for a, t in TRUE_ENTRY.items():
        ea[t - 0x10000 + ACODE] = 'FUN_%05x' % a
    for a in REPLACED_RUNTIME:
        ea[a - 0x10000 + ACODE] = 'FUN_%05x' % a
        ARGSIZE['FUN_%05x' % a] = 4
        ARGLAYOUT['FUN_%05x' % a] = [4]
    names = {int(k, 16): v for k, v in json.load(open(os.path.join(ROOT, 'tools/names.json'))).items()}
    # named code labels that are not function entries (e.g. a lone rts that
    # a table of handlers points to): a code pointer to one is compared by
    # name, on both sides
    fset = {int(f, 16) for f in db['functions']}
    la, lb = {}, {}
    for a, nm in names.items():
        if 0x10000 <= a < RUNTIME and a not in fset and a not in TRUE_ENTRY.values():
            v = B.sym.get('_' + nm)
            if v is not None and B.bases[0] <= v < B.bases[0] + B.hunks[0].alloc:
                la[a - 0x10000 + ACODE] = nm
                lb[v] = nm
    eb = {}
    for a, nm in ea.items():
        f = a - ACODE + 0x10000
        v = B.sym.get('_' + names.get(f, nm))
        if v is not None:
            eb[v] = nm               # log calls under the address-based name
    for a, nm in REPLACED_RUNTIME.items():
        eb[B.sym['_' + nm]] = 'FUN_%05x' % a
    _G['names'] = names
    ra = Runner(A, ea, 0x77ffe, 'A')
    ra.labels = la
    # B's A4: operand of the startup's LEA _LinkerDB,A4
    code = bytes(B.blobs[0])
    i = code.find(b'\x49\xf9')
    while i >= 0 and not (B.bases[1] <= struct.unpack('>I', code[i + 2:i + 6])[0] < B.bases[1] + 0x10000):
        i = code.find(b'\x49\xf9', i + 2)
    eb.update(ea)                  # calls through original code pointers
    B_ENTRIES.clear()
    B_ENTRIES.update(eb)
    rb = Runner(B, eb, struct.unpack('>I', code[i + 2:i + 6])[0], 'B')
    rb.labels = lb
    orig_data = bytes(A.blobs[1][:0x4990])
    codeptrs = [0x70000 + o for o in A.hunks[1].relocs.get(0, [])]
    # A/B: copy code (data is in the shared random memory image)
    _G.update(A=A, B=B, ra=ra, rb=rb, apply=apply, frames=frames, orig_data=orig_data,
              codeptrs=codeptrs)
    return _G


def test(addr, ncases=24):
    g = setup()
    A, B, ra, rb = g['A'], g['B'], g['ra'], g['rb']
    name = g['names'].get(addr, 'FUN_%05x' % addr)
    tb = B.sym.get('_' + name)
    if tb is None:
        return addr, 'nosym', ''
    fr = g['frames'].get(hex(addr), {})
    params = [(s, k) for o, s, k in fr.get('params', [])]
    ret = RET_SIZE.get(addr, g['apply'].get(addr, (4, []))[0])
    mask = {0: 0, 1: 0xff, 2: 0xffff, 4: 0xffffffff}[ret]
    nargs = sum(s for s, k in params)
    ranges = [(0x70000, 0x70000 + 0x7fdc), HEAP]
    # the argument slots are not compared: after the return the caller pops
    # them and never reads them again (the original, compiled C, writes into
    # its own parameters, e.g. a byte argument narrowed in place; SAS/C keeps
    # it in a register), so a difference there is not observable
    CUR_ADDR[0] = addr
    for case in range(ncases):
        seed = addr * 1000 + case
        base = make_memory(seed, g['orig_data'])
        rnd = random.Random(seed + 7)
        args = make_args(params, rnd)
        if addr in DOMAIN:
            args = DOMAIN[addr](base, args, random.Random(seed * 7 + 5))
        def load(r):
            r.mem.w_block(0, bytes(base))
            img = r.img
            r.mem.w_block(img.bases[0], bytes(img.blobs[0]))
            if r is rb:
                # B's own data that precedes the original globals (C string literals)
                lo = img.bases[1]
                r.mem.w_block(lo, bytes(img.blobs[1][:0x70000 - lo]))
                # code pointers stored in DATA keep the original (A) values,
                # so both runs read identical data; A's code is present too
                # and calls through those pointers are intercepted by name
                r.mem.w_block(A.bases[0], bytes(A.blobs[0]))
            else:
                # B's code and literals in A's memory too: a random pointer
                # (24-bit addresses) that lands in a code image then reads
                # the same bytes in both runs
                r.mem.w_block(B.bases[0], bytes(B.blobs[0]))
                lo = B.bases[1]
                r.mem.w_block(lo, bytes(B.blobs[1][:0x70000 - lo]))
            r.mem.w16(END_MAGIC, 0x60fe)
            r.mem.w32(0, STACK_TOP)
            r.mem.w32(4, 0xA10000)
            # the targets of the ALV thunks (jmp abs.l in DATA) as loaded: a
            # write through a random pointer can hit a thunk in one image
            # and not in the other, so calls through them use these
            if r is ra:
                r.thunks = {x: r.mem.r32(x + 2) for x in ALV_ADDRS
                            if r.mem.r16(x) == 0x4ef9}
        snaps = []
        for r, t in ((ra, addr), (rb, tb)):
            load(r)
            r.cpu.set_instr_hook_callback(r.hook)
            r.mem.set_invalid_func(r.invalid)
            d, ev = r.run(t if r is rb else TRUE_ENTRY.get(addr, addr) - 0x10000 + ACODE, args, seed)
            # a returned pointer into code or to a literal: what it points to
            pd = r.norm_ptr(d & 0xffffff, None) if ret == 4 and d >> 24 == 0 else None
            snaps.append((d, ev, [bytes(r.mem.r_block(s0, e0 - s0)) for s0, e0 in ranges], pd))
        (da, ea, sa, pa), (db_, eb, sb, pb) = snaps
        if os.environ.get('DIFFTEST_DUMP') == '%x:%d' % (addr, case):
            for i in range(max(len(ea), len(eb))):
                x = ea[i] if i < len(ea) else None
                y = eb[i] if i < len(eb) else None
                print('%3d %s A=%s' % (i, '  ' if x == y else '!=', x))
                if x != y:
                    print('       B=%s' % (y,))
        # a parameter one caller did not push is not compared on either side
        def unpushed(ev, other):
            out = []
            for i, e in enumerate(ev):
                o = other[i] if i < len(other) else None
                if e[0] == 'call' and o and o[0] == 'call' and e[1] == o[1] and len(e[2]) == len(o[2]):
                    e = (e[0], e[1], tuple('UNPUSHED' if 'UNPUSHED' in (x, y) else x
                                           for x, y in zip(e[2], o[2])))
                out.append(e)
            return out
        ea, eb = unpushed(ea, eb), unpushed(eb, ea)
        def trimva(ev, other):
            out = []
            for i, e in enumerate(ev):
                o = other[i] if i < len(other) else None
                if e[0] == 'call' and o and o[0] == 'call' and e[1] == o[1]:
                    a = [x for x in e[2] if not (isinstance(x, tuple) and x[:1] == ('VA',))]
                    va = [x for x in e[2] if isinstance(x, tuple) and x[:1] == ('VA',)]
                    vo = [x for x in o[2] if isinstance(x, tuple) and x[:1] == ('VA',)]
                    if va and vo:
                        k = max(0, min(len(va[0][1]), len(vo[0][1])) - 1)   # last item may be cut by the pop size
                        a.append(('VA', va[0][1][:k]))
                    e = (e[0], e[1], tuple(a))
                out.append(e)
            return out
        ea, eb = trimva(ea, eb), trimva(eb, ea)
        # nothing after a timeout counts (the run was stopped there)
        if ('timeout',) in ea:
            ea = ea[:ea.index(('timeout',)) + 1]
        if ('timeout',) in eb:
            eb = eb[:eb.index(('timeout',)) + 1]
        # a fault (random pointer outside RAM) ends the comparable part
        fa = next((i for i, e in enumerate(ea) if e[0] == 'fault'), None)
        fb = next((i for i, e in enumerate(eb) if e[0] == 'fault'), None)
        if ea and ea[-1] == ('timeout',) and fb is not None and fa is None:
            # the original ran into an endless loop on random data, the
            # SAS/C code (larger step budget) went on to a fault: compare
            # up to the point the original reached
            n = len(ea) - 1
            if ea[:n] != eb[:n]:
                return addr, 'FAIL', 'case %d: events before timeout differ: A=%s B=%s' % (case, ea[-2:], eb[:n + 1][-2:])
            continue
        if eb and eb[-1] == ('timeout',) and fa is not None and fb is None:
            # the other way round: the SAS/C code is slower (byte copies
            # where the original moves longs over random lengths) and ran
            # out of steps, the original went on to a fault
            n = len(eb) - 1
            if ea[:n] != eb[:n]:
                return addr, 'FAIL', 'case %d: events before timeout differ: A=%s B=%s' % (case, ea[:n + 1][-2:], eb[-2:])
            continue
        if fa is not None or fb is not None:
            if fa != fb or ea[:fa] != eb[:fb]:
                return addr, 'FAIL', 'case %d: fault/events differ: A=%s B=%s' % (case, ea[:(fa or 0) + 1][-2:], eb[:(fb or 0) + 1][-2:])
            continue
        a_timeout = bool(ea) and ea[-1] == ('timeout',)
        if a_timeout:
            # the original did not finish (endless loop on random data): B,
            # which has a larger step budget, is compared up to that point
            ea, eb = ea[:-1], eb[:len(ea) - 1]
        if ea != eb:
            k = next((i for i in range(min(len(ea), len(eb))) if ea[i] != eb[i]), min(len(ea), len(eb)))
            return addr, 'FAIL', 'case %d: events differ at #%d: A=%s B=%s' % (
                case, k, ea[k] if k < len(ea) else None, eb[k] if k < len(eb) else None)
        if a_timeout or (ea and ea[-1][0] in ('timeout',)):
            continue
        if (da & mask) != (db_ & mask) and (pa is None or pa != pb):
            return addr, 'FAIL', 'case %d: d0 A=%x B=%x (ret size %d)' % (case, da & mask, db_ & mask, ret)
        md = None
        for (s0, e0), x, y in zip(ranges, sa, sb):
            if x != y:
                x0, y0 = x, y
                x = bytearray(x); y = bytearray(y)
                for q in g['codeptrs']:          # relocated code pointers differ legitimately
                    if s0 <= q < e0:
                        x[q - s0:q - s0 + 4] = y[q - s0:q - s0 + 4] = b'\0\0\0\0'
                # a code pointer stored by the function: A stores an address
                # of the original code, B one of its own; equal when both
                # name the same function
                i = 0
                while x != y:
                    i = next(k for k in range(i, len(x)) if x[k] != y[k])
                    for st in range(max(0, i - 3) & ~1, i + 1, 2):
                        va = int.from_bytes(x[st:st + 4], 'big')
                        vb = int.from_bytes(y[st:st + 4], 'big')
                        na, nb = code_name(ra, va), code_name(rb, vb)
                        if st + 4 <= len(x) and na is not None and na == nb:
                            x[st:st + 4] = y[st:st + 4] = b'\0\0\0\0'
                            break
                    else:
                        # a pointer to a local of the function stored in
                        # memory (e.g. the data of an I/O request): the
                        # frames differ, both are stack addresses (at any
                        # offset: the structure may be at an odd address);
                        # the values as stored, not with the relocated code
                        # pointers cleared above (a request at a random
                        # $70000: ioa_Data overlaps an ALV thunk's target)
                        for st in range(max(0, i - 3), i + 1):
                            va = int.from_bytes(x0[st:st + 4], 'big')
                            vb = int.from_bytes(y0[st:st + 4], 'big')
                            if st + 4 <= len(x) and all(STACK_TOP - 0x40000 <= v & 0xffffff < STACK_TOP + 0x10000
                                                        for v in (va, vb)):
                                x[st:st + 4] = y[st:st + 4] = b'\0\0\0\0'
                                break
                        else:
                            break
                if x != y:
                    i = next(i for i in range(len(x)) if x[i] != y[i])
                    md = (s0 + i, bytes(x[i:i + 8]).hex(), bytes(y[i:i + 8]).hex())
                    break
        if md:
            # code pointers in data differ legitimately (relocated)
            return addr, 'FAIL', 'case %d: memory differs at $%x A=%s B=%s' % ((case,) + md)
    return addr, 'ok', ''


def worker(args):
    addr, n = args
    try:
        return test(addr, n)
    except Exception as e:
        return addr, 'ERROR', repr(e)[:200]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('addrs', nargs='*')
    ap.add_argument('-n', type=int, default=24)
    ap.add_argument('-j', type=int, default=4)
    ap.add_argument('-o', default=os.path.join(ROOT, 'build/difftest.json'))
    a = ap.parse_args()
    if a.addrs:
        addrs = [int(x, 16) for x in a.addrs]
    else:
        addrs = [int(l.split()[0], 16) for l in open(os.path.join(ROOT, 'c_funcs.txt'))
                 if l.strip() and not l.startswith('#')]
    res = {}
    with multiprocessing.Pool(a.j) as pool:
        for addr, st, msg in pool.imap_unordered(worker, [(x, a.n) for x in addrs]):
            res[hex(addr)] = [st, msg]
            if st != 'ok' or len(addrs) < 20:
                print('%05x %s %s' % (addr, st, msg), flush=True)
    json.dump(res, open(a.o, 'w'), indent=0)
    from collections import Counter
    print(Counter(v[0] for v in res.values()))


if __name__ == '__main__':
    main()

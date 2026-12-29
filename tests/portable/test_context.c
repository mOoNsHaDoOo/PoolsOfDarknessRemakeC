/* test_context.c - the context switch of host/context.c on its own
 * (docs/PORTING.md, phase 7): x86-64 System V (Linux, macOS on Intel),
 * Win64 (mingw, also under wine) and AArch64 (Linux, macOS on Apple
 * silicon).
 *
 *   - ping-pong: a million switches between two contexts, and a ring of 64
 *     contexts that pass the control around;
 *   - callee-saved registers: a helper in assembler fills every register a
 *     call must preserve with a known pattern, switches, and compares them
 *     when it is resumed (each context with its own patterns);
 *   - floating point: each context keeps its own rounding mode (MXCSR and
 *     the x87 control word, FPCR), and a new context inherits the mode of
 *     the one that made it;
 *   - deep recursion with alloca on the new stack, switching away in the
 *     middle (on Windows, an alloca of 256 KB runs the stack probes against
 *     the limits of the TEB that the switch keeps);
 *   - `test_context --return': an entry function that returns ends the
 *     program with code 70 (the Makefile checks it).
 */
#include <fenv.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"

/* host/context.c (the same declarations as host/host.h) */
struct HostContext {
    void *sp;
};
void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void));
void HostContextSwitch(struct HostContext *from, struct HostContext *to);

/* switches like HostContextSwitch, with the callee-saved registers set to
 * pattern + 0, pattern + 1, ... across the switch; the result has a bit
 * set for every register that came back different */
unsigned TestSwitchChecked(struct HostContext *from, struct HostContext *to, uint64_t pattern);

#if defined(__APPLE__)
#define SYM(name)  "_" #name
#else
#define SYM(name)  #name
#endif
#if defined(__ELF__)
#define FUNC_BEGIN(name) ".text\n.globl " SYM(name) "\n.type " SYM(name) ",@function\n" \
                         ".p2align 4\n" SYM(name) ":\n"
#elif defined(_WIN32)
#define FUNC_BEGIN(name) ".text\n.globl " SYM(name) "\n" \
                         ".def " SYM(name) "; .scl 2; .type 32; .endef\n" \
                         ".p2align 4\n" SYM(name) ":\n"
#else
#define FUNC_BEGIN(name) ".text\n.globl " SYM(name) "\n.p2align 4\n" SYM(name) ":\n"
#endif

/* one register against pattern + k: bit `bit' of eax/w0 when different */
#if defined(__x86_64__)
#define CMP_GPR(reg, k, bit) \
    "    leaq " #k "(%rcx), %rdx\n    cmpq %rdx, " reg "\n    je 1f\n" \
    "    orl $" #bit ", %eax\n1:\n"
#define SET_GPR(reg, k)  "    leaq " #k "(%rcx), " reg "\n"
#endif

#if defined(__x86_64__) && defined(_WIN32)
/* rcx from, rdx to, r8 pattern.  Callee-saved: rbx rbp rdi rsi r12-r15
 * xmm6-xmm15 (both halves of each xmm are checked). */
#define SET_XMM(n, k) \
    "    leaq " #k "(%rcx), %rax\n    movq %rax, %xmm" #n "\n" \
    "    punpcklqdq %xmm" #n ", %xmm" #n "\n"
#define CMP_XMM(n, k, bit) \
    "    leaq " #k "(%rcx), %rdx\n" \
    "    movq %xmm" #n ", %r8\n    cmpq %rdx, %r8\n    jne 2f\n" \
    "    pshufd $0x4e, %xmm" #n ", %xmm0\n    movq %xmm0, %r8\n    cmpq %rdx, %r8\n    je 1f\n" \
    "2:  orl $" #bit ", %eax\n1:\n"
__asm__(
    FUNC_BEGIN(TestSwitchChecked)
    "    pushq %rbp\n    pushq %rbx\n    pushq %rdi\n    pushq %rsi\n"
    "    pushq %r12\n    pushq %r13\n    pushq %r14\n    pushq %r15\n"
    "    subq $216, %rsp\n"             /* shadow space, pattern, xmm6-15 */
    "    movups %xmm6, 48(%rsp)\n    movups %xmm7, 64(%rsp)\n"
    "    movups %xmm8, 80(%rsp)\n    movups %xmm9, 96(%rsp)\n"
    "    movups %xmm10, 112(%rsp)\n  movups %xmm11, 128(%rsp)\n"
    "    movups %xmm12, 144(%rsp)\n  movups %xmm13, 160(%rsp)\n"
    "    movups %xmm14, 176(%rsp)\n  movups %xmm15, 192(%rsp)\n"
    "    movq %r8, 32(%rsp)\n"
    "    movq %rcx, %r9\n    movq %r8, %rcx\n"
    SET_GPR("%rbx", 0) SET_GPR("%rbp", 1) SET_GPR("%rdi", 2) SET_GPR("%rsi", 3)
    SET_GPR("%r12", 4) SET_GPR("%r13", 5) SET_GPR("%r14", 6) SET_GPR("%r15", 7)
    SET_XMM(6, 8) SET_XMM(7, 9) SET_XMM(8, 10) SET_XMM(9, 11) SET_XMM(10, 12)
    SET_XMM(11, 13) SET_XMM(12, 14) SET_XMM(13, 15) SET_XMM(14, 16) SET_XMM(15, 17)
    "    movq %r9, %rcx\n"
    "    call " SYM(HostContextSwitch) "\n"
    "    movq 32(%rsp), %rcx\n    xorl %eax, %eax\n"
    CMP_GPR("%rbx", 0, 0x1) CMP_GPR("%rbp", 1, 0x2) CMP_GPR("%rdi", 2, 0x4)
    CMP_GPR("%rsi", 3, 0x8) CMP_GPR("%r12", 4, 0x10) CMP_GPR("%r13", 5, 0x20)
    CMP_GPR("%r14", 6, 0x40) CMP_GPR("%r15", 7, 0x80)
    CMP_XMM(6, 8, 0x100) CMP_XMM(7, 9, 0x200) CMP_XMM(8, 10, 0x400) CMP_XMM(9, 11, 0x800)
    CMP_XMM(10, 12, 0x1000) CMP_XMM(11, 13, 0x2000) CMP_XMM(12, 14, 0x4000)
    CMP_XMM(13, 15, 0x8000) CMP_XMM(14, 16, 0x10000) CMP_XMM(15, 17, 0x20000)
    "    movups 48(%rsp), %xmm6\n    movups 64(%rsp), %xmm7\n"
    "    movups 80(%rsp), %xmm8\n    movups 96(%rsp), %xmm9\n"
    "    movups 112(%rsp), %xmm10\n  movups 128(%rsp), %xmm11\n"
    "    movups 144(%rsp), %xmm12\n  movups 160(%rsp), %xmm13\n"
    "    movups 176(%rsp), %xmm14\n  movups 192(%rsp), %xmm15\n"
    "    addq $216, %rsp\n"
    "    popq %r15\n    popq %r14\n    popq %r13\n    popq %r12\n"
    "    popq %rsi\n    popq %rdi\n    popq %rbx\n    popq %rbp\n"
    "    ret\n"
);
#define CHECKED_REGS 18

#elif defined(__x86_64__)
/* rdi from, rsi to, rdx pattern.  Callee-saved: rbx rbp r12-r15. */
__asm__(
    FUNC_BEGIN(TestSwitchChecked)
    "    pushq %rbp\n    pushq %rbx\n    pushq %r12\n    pushq %r13\n"
    "    pushq %r14\n    pushq %r15\n    pushq %rdx\n"  /* rsp aligned to 16 again */
    "    movq %rdx, %rcx\n"
    SET_GPR("%rbx", 0) SET_GPR("%rbp", 1) SET_GPR("%r12", 2)
    SET_GPR("%r13", 3) SET_GPR("%r14", 4) SET_GPR("%r15", 5)
    "    call " SYM(HostContextSwitch) "\n"
    "    popq %rcx\n    xorl %eax, %eax\n"
    CMP_GPR("%rbx", 0, 0x1) CMP_GPR("%rbp", 1, 0x2) CMP_GPR("%r12", 2, 0x4)
    CMP_GPR("%r13", 3, 0x8) CMP_GPR("%r14", 4, 0x10) CMP_GPR("%r15", 5, 0x20)
    "    popq %r15\n    popq %r14\n    popq %r13\n    popq %r12\n"
    "    popq %rbx\n    popq %rbp\n"
    "    ret\n"
);
#define CHECKED_REGS 6

#elif defined(__aarch64__)
/* x0 from, x1 to, x2 pattern.  Callee-saved: x19-x28, x29 (the frame
 * pointer, which must come back as this frame), d8-d15 (the low halves of
 * v8-v15).  x18 is not touched (the platform register of macOS). */
#define SET_X(n, k)  "    add x" #n ", x2, #" #k "\n"
#define CMP_X(n, k, bit) \
    "    add x9, x2, #" #k "\n    cmp x" #n ", x9\n    cset w10, ne\n" \
    "    orr w0, w0, w10, lsl #" #bit "\n"
#define SET_D(n, k)  "    add x9, x2, #" #k "\n    fmov d" #n ", x9\n"
#define CMP_D(n, k, bit) \
    "    add x9, x2, #" #k "\n    fmov x11, d" #n "\n    cmp x11, x9\n    cset w10, ne\n" \
    "    orr w0, w0, w10, lsl #" #bit "\n"
__asm__(
    FUNC_BEGIN(TestSwitchChecked)
    "    stp x29, x30, [sp, #-176]!\n"
    "    mov x29, sp\n"
    "    stp x19, x20, [sp, #16]\n    stp x21, x22, [sp, #32]\n"
    "    stp x23, x24, [sp, #48]\n    stp x25, x26, [sp, #64]\n"
    "    stp x27, x28, [sp, #80]\n"
    "    stp d8, d9, [sp, #96]\n      stp d10, d11, [sp, #112]\n"
    "    stp d12, d13, [sp, #128]\n   stp d14, d15, [sp, #144]\n"
    "    str x2, [sp, #160]\n"
    SET_X(19, 0) SET_X(20, 1) SET_X(21, 2) SET_X(22, 3) SET_X(23, 4)
    SET_X(24, 5) SET_X(25, 6) SET_X(26, 7) SET_X(27, 8) SET_X(28, 9)
    SET_D(8, 10) SET_D(9, 11) SET_D(10, 12) SET_D(11, 13) SET_D(12, 14)
    SET_D(13, 15) SET_D(14, 16) SET_D(15, 17)
    "    bl " SYM(HostContextSwitch) "\n"
    "    ldr x2, [sp, #160]\n"
    "    mov w0, #0\n"
    CMP_X(19, 0, 0) CMP_X(20, 1, 1) CMP_X(21, 2, 2) CMP_X(22, 3, 3) CMP_X(23, 4, 4)
    CMP_X(24, 5, 5) CMP_X(25, 6, 6) CMP_X(26, 7, 7) CMP_X(27, 8, 8) CMP_X(28, 9, 9)
    CMP_D(8, 10, 10) CMP_D(9, 11, 11) CMP_D(10, 12, 12) CMP_D(11, 13, 13)
    CMP_D(12, 14, 14) CMP_D(13, 15, 15) CMP_D(14, 16, 16) CMP_D(15, 17, 17)
    "    mov x9, sp\n    cmp x29, x9\n    cset w10, ne\n    orr w0, w0, w10, lsl #18\n"
    "    ldp x19, x20, [sp, #16]\n    ldp x21, x22, [sp, #32]\n"
    "    ldp x23, x24, [sp, #48]\n    ldp x25, x26, [sp, #64]\n"
    "    ldp x27, x28, [sp, #80]\n"
    "    ldp d8, d9, [sp, #96]\n      ldp d10, d11, [sp, #112]\n"
    "    ldp d12, d13, [sp, #128]\n   ldp d14, d15, [sp, #144]\n"
    "    ldp x29, x30, [sp], #176\n"
    "    ret\n"
);
#define CHECKED_REGS 19

#else
#error "test_context.c: no register check for this processor"
#endif

#define STACK_SIZE  (1024 * 1024)
#define BIG_STACK   (8 * 1024 * 1024)

static struct HostContext main_ctx, ctx_a, ctx_b;

/* a stack from the C heap, as the arena gives one to the game */
static void *new_stack(size_t size)
{
    void *p = calloc(1, size);

    if (p == NULL) {
        fprintf(stderr, "test_context: no memory\n");
        exit(2);
    }
    return p;
}

/* ---- ping-pong */

#define PING_COUNT  1000000L
static volatile long ping_a, ping_b;

static void ping_entry_a(void)
{
    for (;;) {
        ping_a++;
        HostContextSwitch(&ctx_a, &main_ctx);
    }
}

static void ping_entry_b(void)
{
    for (;;) {
        ping_b += 2;
        HostContextSwitch(&ctx_b, &ctx_a);      /* a goes back to main */
    }
}

static void test_ping(void)
{
    void *sa = new_stack(STACK_SIZE), *sb = new_stack(STACK_SIZE);
    long i;

    ping_a = ping_b = 0;
    HostContextMake(&ctx_a, sa, STACK_SIZE, ping_entry_a);
    for (i = 0; i < PING_COUNT; i++)
        HostContextSwitch(&main_ctx, &ctx_a);
    CHECK_EQ(ping_a, PING_COUNT);
    /* main -> b -> a -> main */
    HostContextMake(&ctx_b, sb, STACK_SIZE, ping_entry_b);
    for (i = 0; i < 1000; i++)
        HostContextSwitch(&main_ctx, &ctx_b);
    CHECK_EQ(ping_b, 2000);
    CHECK_EQ(ping_a, PING_COUNT + 1000);
    free(sa);
    free(sb);
}

/* ---- a ring of contexts */

#define RING  64
#define ROUNDS 1000
static struct HostContext ring[RING];
static volatile long ring_visits[RING];
static volatile int ring_bad;

static void ring_entry(void)
{
    static volatile int next_id;
    int id = next_id++;                 /* kept in a register or on this stack */
    long seen = 0;

    for (;;) {
        if (ring_visits[id] != seen)
            ring_bad = 1;
        ring_visits[id] = ++seen;
        HostContextSwitch(&ring[id], id + 1 < RING ? &ring[id + 1] : &main_ctx);
    }
}

static void test_ring(void)
{
    void *stacks[RING];
    int i, r;

    for (i = 0; i < RING; i++) {
        stacks[i] = new_stack(64 * 1024);
        HostContextMake(&ring[i], stacks[i], 64 * 1024, ring_entry);
    }
    for (r = 0; r < ROUNDS; r++)
        HostContextSwitch(&main_ctx, &ring[0]);
    for (i = 0; i < RING; i++)
        CHECK_EQ(ring_visits[i], ROUNDS);
    CHECK(!ring_bad);
    for (i = 0; i < RING; i++)
        free(stacks[i]);
}

/* ---- callee-saved registers */

#define REG_ROUNDS 20000
static volatile unsigned reg_bad_a;

static void regs_entry(void)
{
    uint64_t i;

    for (i = 0;; i++)
        reg_bad_a |= TestSwitchChecked(&ctx_a, &main_ctx,
                                       0xa5a5000000000000ull + (i << 8));
}

static void test_registers(void)
{
    void *sa = new_stack(STACK_SIZE);
    unsigned bad = 0;
    uint64_t i;

    reg_bad_a = 0;
    HostContextMake(&ctx_a, sa, STACK_SIZE, regs_entry);
    HostContextSwitch(&main_ctx, &ctx_a);       /* a waits in its first switch */
    for (i = 0; i < REG_ROUNDS; i++)
        bad |= TestSwitchChecked(&main_ctx, &ctx_a, 0x3c3c000000000000ull + (i << 8));
    CHECK_EQ(bad, 0);
    CHECK_EQ(reg_bad_a, 0);
    printf("test_context: %d callee-saved registers checked across %d switches\n",
           CHECKED_REGS, 2 * REG_ROUNDS);
    free(sa);
}

/* ---- floating point state */

static volatile int fp_inherited, fp_bad_a;

/* 1/3 in the rounding mode in force */
static double third(void)
{
    volatile double one = 1.0, three = 3.0;

    return one / three;
}

static void fp_entry(void)
{
    double up;

    fp_inherited = fegetround();
    fesetround(FE_UPWARD);
    up = third();
    for (;;) {
        HostContextSwitch(&ctx_a, &main_ctx);
        if (fegetround() != FE_UPWARD || third() != up)
            fp_bad_a = 1;
    }
}

static void test_fp(void)
{
    void *sa = new_stack(STACK_SIZE);
    double zero_mode;
    int i;

    fesetround(FE_DOWNWARD);
    HostContextMake(&ctx_a, sa, STACK_SIZE, fp_entry);   /* inherits downward */
    fesetround(FE_TOWARDZERO);
    zero_mode = third();
    for (i = 0; i < 1000; i++) {
        HostContextSwitch(&main_ctx, &ctx_a);
        CHECK(fegetround() == FE_TOWARDZERO);
        CHECK(third() == zero_mode);
    }
    CHECK(fp_inherited == FE_DOWNWARD);
    CHECK(!fp_bad_a);
    fesetround(FE_TONEAREST);
    {
        double near_mode = third();

        fesetround(FE_UPWARD);
        CHECK(third() != zero_mode);    /* (the modes really differ) */
        fesetround(FE_TONEAREST);
        CHECK(third() == near_mode);
    }
    free(sa);
}

/* ---- deep recursion with alloca on a context stack */

#define DEPTH  2000
#define FRAME_BYTES 1000
static volatile int deep_bad, deep_done;
static volatile long deep_switches;

static unsigned deep(int level)
{
    unsigned char *buf = __builtin_alloca(FRAME_BYTES);
    unsigned sum = 0;
    int i;

    for (i = 0; i < FRAME_BYTES; i++)
        buf[i] = (unsigned char)(level * 7 + i);
    if (level % 250 == 0) {
        deep_switches++;
        HostContextSwitch(&ctx_a, &main_ctx);
    }
    if (level < DEPTH)
        sum = deep(level + 1);
    for (i = 0; i < FRAME_BYTES; i++)
        if (buf[i] != (unsigned char)(level * 7 + i))
            deep_bad = 1;
    return sum + buf[level % FRAME_BYTES];
}

/* 256 KB at once: the stack probes of Windows touch each page of it */
static void big_alloca(void)
{
    volatile unsigned char *big = __builtin_alloca(256 * 1024);

    big[0] = 1;
    big[256 * 1024 - 1] = 2;
    if (big[0] + big[256 * 1024 - 1] != 3)
        deep_bad = 1;
}

static void deep_entry(void)
{
    big_alloca();
    deep(0);
    deep_done = 1;
    for (;;)
        HostContextSwitch(&ctx_a, &main_ctx);
}

/* the main context dirties its own stack between the switches */
static int main_side(int n)
{
    volatile char pad[512];

    pad[0] = (char)n;
    return n == 0 ? pad[0] : main_side(n - 1) + pad[0];
}

static void test_deep(void)
{
    void *sa = new_stack(BIG_STACK);
    int i;

    deep_bad = deep_done = 0;
    deep_switches = 0;
    HostContextMake(&ctx_a, sa, BIG_STACK, deep_entry);
    for (i = 0; i < 100 && !deep_done; i++) {
        HostContextSwitch(&main_ctx, &ctx_a);
        main_side(100);
    }
    CHECK(deep_done);
    CHECK(!deep_bad);
    CHECK_EQ(deep_switches, DEPTH / 250 + 1);
    free(sa);
}

/* ---- an entry function that returns (the Makefile expects code 70) */

static void returning_entry(void)
{
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--return") == 0) {
        void *s = new_stack(STACK_SIZE);

        HostContextMake(&ctx_a, s, STACK_SIZE, returning_entry);
        HostContextSwitch(&main_ctx, &ctx_a);
        fprintf(stderr, "test_context: the returning context came back\n");
        return 1;
    }
    test_ping();
    test_ring();
    test_registers();
    test_fp();
    test_deep();
    return test_done("test_context");
}

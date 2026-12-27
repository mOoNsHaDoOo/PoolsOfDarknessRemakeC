/* context.c - the contexts of the host build (host/host.h): the game runs
 * on a stack of its own (host/runtime.c) and so does every task it starts
 * (host/exec.c), one at a time in the same thread.  A small switch of our
 * own in place of ucontext (deprecated on macOS, missing on Windows): it
 * keeps the registers that a call must preserve on the stack of the
 * context it leaves, saves the stack pointer, and takes the other's.
 *
 *   x86-64 System V (Linux, macOS on Intel): rbx rbp r12-r15, MXCSR and the
 *     x87 control word.
 *   x86-64 Windows: rbx rbp rdi rsi r12-r15, xmm6-xmm15, MXCSR, the x87
 *     control word, and the stack of the thread as the TEB describes it
 *     (base, limit, deallocation stack), which stack probes and the
 *     exception dispatcher check: they follow the stack of the context.
 *   AArch64 (Linux, macOS): x19-x29, lr, sp, d8-d15 and FPCR; x18 is never
 *     touched (it belongs to the system on macOS and Windows).
 *
 * A new context starts in a small entry stub that calls entry() with the
 * frame pointer cleared (the end of the backtrace) and stops the program
 * if entry() returns.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct HostContext {
    void *sp;
};

void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void));
void HostContextSwitch(struct HostContext *from, struct HostContext *to);

/* entry() of a context returned: there is nowhere to go back to */
void HostContextReturned(void);
void HostContextReturned(void)
{
    fputs("pod: fatal: a context returned from its entry function\n", stderr);
    exit(70);
}

#if defined(__APPLE__)
#define SYM(name)  "_" #name
#else
#define SYM(name)  #name
#endif

#if defined(__ELF__)
#define FUNC_BEGIN(name) \
    ".text\n.globl " SYM(name) "\n.hidden " SYM(name) "\n.type " SYM(name) ",@function\n" \
    ".p2align 4\n" SYM(name) ":\n"
#define FUNC_END(name)  ".size " SYM(name) ", .-" SYM(name) "\n"
#elif defined(__APPLE__)
#define FUNC_BEGIN(name) \
    ".text\n.globl " SYM(name) "\n.private_extern " SYM(name) "\n.p2align 4\n" SYM(name) ":\n"
#define FUNC_END(name)  ""
#elif defined(_WIN32)
#define FUNC_BEGIN(name) \
    ".text\n.globl " SYM(name) "\n.def " SYM(name) "; .scl 2; .type 32; .endef\n" \
    ".p2align 4\n" SYM(name) ":\n"
#define FUNC_END(name)  ""
#else
#error "context.c: unknown object format"
#endif

/* ------------------------------------------------------------------ */
#if defined(__x86_64__) && defined(_WIN32)

/* The frame a switch leaves on the stack, from the saved stack pointer up
 * (264 bytes), as HostContextSwitch below pushes it. */
struct Frame {
    uint8_t xmm[10][16];                /* xmm6-xmm15 */
    uint32_t mxcsr;
    uint16_t fpcw, pad;
    uint64_t dealloc_stack;             /* TEB 0x1478 */
    uint64_t stack_limit;               /* TEB 0x10 */
    uint64_t stack_base;                /* TEB 0x08 */
    uint64_t r15, r14, r13, r12, rsi, rdi, rbx, rbp;
    uint64_t ret;
};
_Static_assert(sizeof(struct Frame) == 264 && offsetof(struct Frame, dealloc_stack) == 168,
               "the frame of HostContextSwitch");

void HostContextBoot(void);

/* rcx: from, rdx: to */
__asm__(
    FUNC_BEGIN(HostContextSwitch)
    "    pushq %rbp\n"
    "    pushq %rbx\n"
    "    pushq %rdi\n"
    "    pushq %rsi\n"
    "    pushq %r12\n"
    "    pushq %r13\n"
    "    pushq %r14\n"
    "    pushq %r15\n"
    "    movq %gs:0x08, %rax\n"
    "    pushq %rax\n"
    "    movq %gs:0x10, %rax\n"
    "    pushq %rax\n"
    "    movq %gs:0x1478, %rax\n"
    "    pushq %rax\n"
    "    subq $168, %rsp\n"
    "    stmxcsr 160(%rsp)\n"
    "    fnstcw 164(%rsp)\n"
    "    movups %xmm6, 0(%rsp)\n"
    "    movups %xmm7, 16(%rsp)\n"
    "    movups %xmm8, 32(%rsp)\n"
    "    movups %xmm9, 48(%rsp)\n"
    "    movups %xmm10, 64(%rsp)\n"
    "    movups %xmm11, 80(%rsp)\n"
    "    movups %xmm12, 96(%rsp)\n"
    "    movups %xmm13, 112(%rsp)\n"
    "    movups %xmm14, 128(%rsp)\n"
    "    movups %xmm15, 144(%rsp)\n"
    "    movq %rsp, (%rcx)\n"
    "    movq (%rdx), %rsp\n"
    "    movups 0(%rsp), %xmm6\n"
    "    movups 16(%rsp), %xmm7\n"
    "    movups 32(%rsp), %xmm8\n"
    "    movups 48(%rsp), %xmm9\n"
    "    movups 64(%rsp), %xmm10\n"
    "    movups 80(%rsp), %xmm11\n"
    "    movups 96(%rsp), %xmm12\n"
    "    movups 112(%rsp), %xmm13\n"
    "    movups 128(%rsp), %xmm14\n"
    "    movups 144(%rsp), %xmm15\n"
    "    ldmxcsr 160(%rsp)\n"
    "    fldcw 164(%rsp)\n"
    "    addq $168, %rsp\n"
    "    popq %rax\n"
    "    movq %rax, %gs:0x1478\n"
    "    popq %rax\n"
    "    movq %rax, %gs:0x10\n"
    "    popq %rax\n"
    "    movq %rax, %gs:0x08\n"
    "    popq %r15\n"
    "    popq %r14\n"
    "    popq %r13\n"
    "    popq %r12\n"
    "    popq %rsi\n"
    "    popq %rdi\n"
    "    popq %rbx\n"
    "    popq %rbp\n"
    "    ret\n"
    FUNC_END(HostContextSwitch)
    /* the first code of a context: rsp is the top of its stack (aligned to
     * 16), r12 entry, r13 HostContextReturned; the 32 bytes of home space
     * of the callee are zero (the stack comes cleared), which also ends the
     * chain of return addresses */
    FUNC_BEGIN(HostContextBoot)
    "    xorl %ebp, %ebp\n"
    "    subq $32, %rsp\n"
    "    call *%r12\n"
    "    call *%r13\n"
    "    ud2\n"
    FUNC_END(HostContextBoot)
);

void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void))
{
    uintptr_t bottom = (uintptr_t)stack;
    uintptr_t top = (bottom + size) & ~(uintptr_t)15;
    struct Frame *f = (struct Frame *)(top - sizeof(struct Frame));
    uint32_t mxcsr;
    uint16_t fpcw;

    __asm__ volatile ("stmxcsr %0" : "=m"(mxcsr));
    __asm__ volatile ("fnstcw %0" : "=m"(fpcw));
    *f = (struct Frame){ 0 };
    f->mxcsr = mxcsr;
    f->fpcw = fpcw;
    f->stack_base = top;                /* the whole stack is committed */
    f->stack_limit = bottom;
    f->dealloc_stack = bottom;
    f->r12 = (uint64_t)(uintptr_t)entry;
    f->r13 = (uint64_t)(uintptr_t)HostContextReturned;
    f->ret = (uint64_t)(uintptr_t)HostContextBoot;
    ctx->sp = f;
}

/* ------------------------------------------------------------------ */
#elif defined(__x86_64__)

/* The frame a switch leaves on the stack, from the saved stack pointer up
 * (64 bytes). */
struct Frame {
    uint32_t mxcsr;
    uint16_t fpcw, pad;
    uint64_t r15, r14, r13, r12, rbx, rbp;
    uint64_t ret;
};
_Static_assert(sizeof(struct Frame) == 64, "the frame of HostContextSwitch");

void HostContextBoot(void);

/* rdi: from, rsi: to */
__asm__(
    FUNC_BEGIN(HostContextSwitch)
    "    pushq %rbp\n"
    "    pushq %rbx\n"
    "    pushq %r12\n"
    "    pushq %r13\n"
    "    pushq %r14\n"
    "    pushq %r15\n"
    "    subq $8, %rsp\n"
    "    stmxcsr (%rsp)\n"
    "    fnstcw 4(%rsp)\n"
    "    movq %rsp, (%rdi)\n"
    "    movq (%rsi), %rsp\n"
    "    ldmxcsr (%rsp)\n"
    "    fldcw 4(%rsp)\n"
    "    addq $8, %rsp\n"
    "    popq %r15\n"
    "    popq %r14\n"
    "    popq %r13\n"
    "    popq %r12\n"
    "    popq %rbx\n"
    "    popq %rbp\n"
    "    ret\n"
    FUNC_END(HostContextSwitch)
    /* the first code of a context: rsp is the top of its stack (aligned to
     * 16), r12 entry, r13 HostContextReturned */
    FUNC_BEGIN(HostContextBoot)
    "    xorl %ebp, %ebp\n"
    "    call *%r12\n"
    "    call *%r13\n"
    "    ud2\n"
    FUNC_END(HostContextBoot)
);

void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void))
{
    uintptr_t top = ((uintptr_t)stack + size) & ~(uintptr_t)15;
    struct Frame *f = (struct Frame *)(top - sizeof(struct Frame));
    uint32_t mxcsr;
    uint16_t fpcw;

    __asm__ volatile ("stmxcsr %0" : "=m"(mxcsr));
    __asm__ volatile ("fnstcw %0" : "=m"(fpcw));
    *f = (struct Frame){ 0 };
    f->mxcsr = mxcsr;
    f->fpcw = fpcw;
    f->r12 = (uint64_t)(uintptr_t)entry;
    f->r13 = (uint64_t)(uintptr_t)HostContextReturned;
    f->ret = (uint64_t)(uintptr_t)HostContextBoot;
    ctx->sp = f;
}

/* ------------------------------------------------------------------ */
#elif defined(__aarch64__)

/* The frame a switch leaves on the stack, from the saved stack pointer up
 * (176 bytes, a multiple of 16 as sp must always be). */
struct Frame {
    uint64_t x19, x20, x21, x22, x23, x24, x25, x26, x27, x28;
    uint64_t x29, x30;                  /* frame pointer, return address */
    uint64_t d8, d9, d10, d11, d12, d13, d14, d15;
    uint64_t fpcr, pad;
};
_Static_assert(sizeof(struct Frame) == 176 && offsetof(struct Frame, x29) == 80
               && offsetof(struct Frame, d8) == 96, "the frame of HostContextSwitch");

void HostContextBoot(void);

/* x0: from, x1: to */
__asm__(
    FUNC_BEGIN(HostContextSwitch)
    "    sub sp, sp, #176\n"
    "    stp x19, x20, [sp, #0]\n"
    "    stp x21, x22, [sp, #16]\n"
    "    stp x23, x24, [sp, #32]\n"
    "    stp x25, x26, [sp, #48]\n"
    "    stp x27, x28, [sp, #64]\n"
    "    stp x29, x30, [sp, #80]\n"
    "    stp d8, d9, [sp, #96]\n"
    "    stp d10, d11, [sp, #112]\n"
    "    stp d12, d13, [sp, #128]\n"
    "    stp d14, d15, [sp, #144]\n"
    "    mrs x9, fpcr\n"
    "    str x9, [sp, #160]\n"
    "    mov x9, sp\n"
    "    str x9, [x0]\n"
    "    ldr x9, [x1]\n"
    "    mov sp, x9\n"
    "    ldp x19, x20, [sp, #0]\n"
    "    ldp x21, x22, [sp, #16]\n"
    "    ldp x23, x24, [sp, #32]\n"
    "    ldp x25, x26, [sp, #48]\n"
    "    ldp x27, x28, [sp, #64]\n"
    "    ldp x29, x30, [sp, #80]\n"
    "    ldp d8, d9, [sp, #96]\n"
    "    ldp d10, d11, [sp, #112]\n"
    "    ldp d12, d13, [sp, #128]\n"
    "    ldp d14, d15, [sp, #144]\n"
    "    ldr x9, [sp, #160]\n"
    "    msr fpcr, x9\n"
    "    add sp, sp, #176\n"
    "    ret\n"
    FUNC_END(HostContextSwitch)
    /* the first code of a context (the x30 of its frame): sp is the top of
     * its stack, x19 entry, x20 HostContextReturned, x29 zero */
    FUNC_BEGIN(HostContextBoot)
    "    mov x30, xzr\n"
    "    blr x19\n"
    "    blr x20\n"
    "    brk #0\n"
    FUNC_END(HostContextBoot)
);

void HostContextMake(struct HostContext *ctx, void *stack, size_t size, void (*entry)(void))
{
    uintptr_t top = ((uintptr_t)stack + size) & ~(uintptr_t)15;
    struct Frame *f = (struct Frame *)(top - sizeof(struct Frame));
    uint64_t fpcr;

    __asm__ volatile ("mrs %0, fpcr" : "=r"(fpcr));
    *f = (struct Frame){ 0 };
    f->fpcr = fpcr;
    f->x19 = (uint64_t)(uintptr_t)entry;
    f->x20 = (uint64_t)(uintptr_t)HostContextReturned;
    f->x30 = (uint64_t)(uintptr_t)HostContextBoot;
    ctx->sp = f;
}

#else
#error "context.c: no context switch for this processor"
#endif

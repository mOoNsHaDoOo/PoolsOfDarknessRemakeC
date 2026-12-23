/* runtime_lib.h - module m5A8D4 ($5A8D4-$5B930), first part
 * ($5A8D4-$5B12A): the rest of the Lattice runtime (string functions,
 * 32-bit arithmetic, BeginIO, exit).  Hand-written interface of
 * src/runtime_lib.c.  The ports and IO requests, strcpy, strlen, NewList
 * and the OS library stubs of this range are taken from the SAS/C
 * libraries (include/pod_libc.h, include/pod_lib13.h); the sound driver
 * that follows ($5B12A-$5B930) has its own interface. */
#ifndef POD_RUNTIME_LIB_H
#define POD_RUNTIME_LIB_H

/* one step of the dbeq/dbra counting loops of the Lattice string
 * functions (count: a uint32_t lvalue): the count is decremented, and the
 * loop goes on unless its low word has wrapped to $FFFF and the whole
 * count has become negative.  For a count >= 0 this is "count-- > 0";
 * a negative count only uses its low word. */
#define COUNT_DOWN(count)  (--(count), ((count) & 0xffff) != 0xffff || (int32_t)(count) >= 0)

/* an exit handler (ExitHandlerList) */
struct ExitHandler {
    struct ExitHandler *next;
    void (*handler)(void);              /* $04 */
};

/* an entry of the Lattice file table (UfbTable, UfbCount entries) */
struct Ufb {
    int32_t handle;                     /* DOS file handle, 0: free */
    uint16_t flags;                     /* $04 UFB_ */
};

#define UFB_NO_CLOSE  0x8000            /* standard input/output of the CLI: not closed */

/* StrConsoleStar2 [$5A8D4] (data in the code hunk): "*", the name
 * OpenToolWindow opens as standard output; the disassembly took its two
 * bytes for an instruction falling into StrCat. */
extern __far char StrConsoleStar2[];

char *StrCat(char *dest, const char *src);
char *StrNCpy(char *dest, const char *src, int32_t count);

/* LongMul [$5A91A], LongDivS [$5AAC2], LongModS [$5AAEA], LongModU
 * [$5AB04], LongDivU [$5AB10], LongDivModU [$5AB1A] (in assembler): the
 * 32-bit multiplication and division of the Lattice runtime, called by
 * the assembler code with the operands in D0/D1.  They return the result
 * in D0 (LongDivModU: quotient in D0 and remainder in D1), keep every
 * other register (D1 too, except LongDivModU) and leave the flags set by
 * the result, which the callers may test without a TST: a C function
 * gives no such guarantees.  The C code uses the operators * / %, which
 * SAS/C compiles with its own routines. */
#ifdef POD_HOST
/* the host build has them in C (host/arith.c), with the same results */
int32_t LongMul(int32_t a, int32_t b);
int32_t LongDivS(int32_t dividend, int32_t divisor);
int32_t LongModS(int32_t dividend, int32_t divisor);
uint32_t LongModU(uint32_t dividend, uint32_t divisor);
uint32_t LongDivU(uint32_t dividend, uint32_t divisor);
uint32_t LongDivModU(uint32_t dividend, uint32_t divisor, uint32_t *remainder);
#else
void LongMul(void);
void LongDivS(void);
void LongModS(void);
void LongModU(void);
void LongDivU(void);
void LongDivModU(void);
#endif

void DoBeginIO(void *request);
void RunExitHandlers(int16_t code);

/* RuntimeExit [$5ABBA] (in assembler): the end of the program: closes the
 * files of the file table, calls the cleanup hook, unlocks the start
 * directory, closes the libraries the runtime opened, resets the FPU in
 * supervisor mode, frees the command line or replies to the Workbench
 * message, closes dos.library and returns to the caller of CStartup by
 * reloading the stack pointer saved there.  Neither the supervisor code
 * nor that return can be written in C. */
void RuntimeExit(int16_t code);

/* RuntimeExitTail [$5ACEC] (in assembler, unreferenced): the epilogue the
 * compiler left after the end of RuntimeExit, which never gets there; it
 * pops registers it never saved, so it has no C equivalent. */
void RuntimeExitTail(void);

int32_t CloseFileDesc(int16_t fd);

#endif

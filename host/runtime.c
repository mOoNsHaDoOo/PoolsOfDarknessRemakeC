/* runtime.c - the parts of the Lattice runtime and of the start-up that
 * stay in assembler in the Amiga build (asm/m10000.asm, m5a2da.asm,
 * m5a4ce.asm, m5a8d4.asm), written for the host (docs/PORTING.md).
 *
 * StartupCode and CStartup: AmigaDOS jumps to the first byte of the code
 * hunk, CStartup loads A4, clears the BSS, saves the stack pointer, opens
 * dos.library and calls RuntimeMain.  On the host main() (host/main.c)
 * does that work and HostRunGame calls RuntimeMain on a stack of the game
 * (allocated below 2 GB, host/memory.c).  RuntimeExit goes back to main()
 * by switching back to its context, as the original reloads the stack
 * pointer saved by CStartup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "host.h"

#define GAME_STACK_SIZE  (1L << 20)     /* the original runs with "stack 200000" */
#define UFB_NO_CLOSE     0x8000

/* objects of the original that the runtime uses (DATA hunk: hostdata.c) */
extern struct Ufb *UfbTable;
extern int16_t UfbCount;
extern int16_t StartupArgc;
extern char **StartupArgv;
extern char *CmdLineBuffer;
extern int16_t CmdLineSize;

static ucontext_t main_context, game_context;
int (*HostTestEntry)(void);
static uint8_t *game_stack;
static int exit_code;
static char *game_args;
static int32_t game_arg_length;

/*
 * StartupCode [$10000], CStartup [$5A45C]: see above; never called on the host.
 */
void StartupCode(void)
{
    HostFatal("StartupCode called");
}

void CStartup(void)
{
    HostFatal("CStartup called");
}

/* GetA4 [$5A4CE], CallSavingA4 [$5A44A], ReturnRestoringA4 [$5A456]: the
 * small data base in A4; nothing to do on the host */
void GetA4(void) { }
void CallSavingA4(void) { }
void ReturnRestoringA4(void) { }

/* RuntimeExitTail [$5ACEC]: never reached in the original either */
void RuntimeExitTail(void)
{
    HostFatal("RuntimeExitTail called");
}

/* CharmedEffectTail [$24270], HighlightedEffectTail [$256B2]: an "rts"
 * alone used as an effect handler (src/effect_handlers.c) */
void CharmedEffectTail(void) { }
void HighlightedEffectTail(void) { }

/*
 * RuntimeMain [$5A4D6]
 * The file table, the command line (the host process comes from the CLI:
 * host/exec.c), the standard files, GameMain and exit.
 */
void RuntimeMain(int32_t arg_length, char *args)
{
    struct PodStartupProcess *process;

    UfbTable = AllocMem((uint32_t)(UfbCount * sizeof(struct Ufb)), 0x10000);
    if (UfbTable == NULL) {
        Alert(0x10000, NULL);
        return;
    }
    UfbTable[0].flags = 0;
    UfbTable[2].flags = 1;
    UfbTable[1].flags = 1;
    /* (StackBottom and its "MANX" mark: the host has no stack check) */
    process = FindTask(NULL);
    if (process->cli != 0) {
        ParseCommandLine(process, arg_length, args);
        UfbTable[0].flags |= UFB_NO_CLOSE;
        UfbTable[1].flags |= UFB_NO_CLOSE;
    } else {
        HostFatal("started from Workbench");
    }
    UfbTable[0].handle = Input();
    UfbTable[1].handle = Output();
    if (process->console_task != NULL)
        UfbTable[2].handle = Open(StrConsoleStar2, 1005);
    if (HostTestEntry != NULL)          /* a test in the context of the game */
        HostExitGame(HostTestEntry());
    GameMain(StartupArgc, StartupArgv);
    RunExitHandlers(0);                 /* (D0 of GameMain, which returns nothing) */
}

/*
 * RuntimeExit [$5ABBA]
 * Closes the files of the table and frees it, frees the command line,
 * then goes back to main().  (The exit function, the directory lock, the
 * restored address and the libraries of the runtime are never set by
 * the game; the FPU reset has no meaning on the host.)
 */
void RuntimeExit(int16_t code)
{
    int16_t fd;

    if (UfbTable != NULL) {
        for (fd = 0; fd < UfbCount; fd++)
            CloseFileDesc(fd);
        FreeMem(UfbTable, (uint32_t)(UfbCount * sizeof(struct Ufb)));
        UfbTable = NULL;
    }
    if (CmdLineBuffer != NULL) {
        FreeMem(CmdLineBuffer, (uint32_t)CmdLineSize);
        FreeMem(StartupArgv, (uint32_t)((StartupArgc + 1) * sizeof(char *)));
        CmdLineBuffer = NULL;
    }
    HostExitGame(code);
}

void HostExitGame(int code)
{
    HOST_TRACE("exit(%d)", code);
    exit_code = code;
    swapcontext(&game_context, &main_context);
    HostFatal("the game went on after its end");
}

static void game_entry(void)
{
    RuntimeMain(game_arg_length, game_args);
    HostExitGame(0);
}

/* runs the game on its own stack; returns its exit code */
int HostRunGame(int argc, char **argv)
{
    size_t length = 1;
    int i;

    for (i = 1; i < argc; i++)
        length += strlen(argv[i]) + 1;
    game_args = HostAlloc(length + 1);
    for (i = 1; i < argc; i++) {
        if (i > 1)
            strcat(game_args, " ");
        strcat(game_args, argv[i]);
    }
    strcat(game_args, "\n");            /* as the CLI passes it */
    game_arg_length = (int32_t)strlen(game_args);

    game_stack = HostAlloc(GAME_STACK_SIZE);
    if (game_stack == NULL || getcontext(&game_context) != 0)
        HostFatal("cannot prepare the stack of the game");
    game_context.uc_stack.ss_sp = game_stack;
    game_context.uc_stack.ss_size = GAME_STACK_SIZE;
    game_context.uc_link = &main_context;
    makecontext(&game_context, game_entry, 0);
    if (swapcontext(&main_context, &game_context) != 0)
        HostFatal("cannot start the game");
    return exit_code;
}

/* getreg() of the host (pod_regs.h): there is no register left by the
 * caller; 0, a defined value, for every register */
long HostGetReg(int reg)
{
    HOST_TRACE("getreg(%d) = 0", reg);
    return 0;
}

/* FUNCTION_AS of the host (pod_types.h) */
AnyFunction HostFunctionAs(AnyFunction fn)
{
    return fn;
}

/* HostDataCheck (generated hostdata.c) found a layout it did not expect */
int HostDataBad;

/* a name for a place inside another object (`.set' in hostdata.c) */
void HostDataPlace(const char *name, const void *alias, const void *place)
{
    if (alias != place)
        HostDataProblem(name);
}

void HostDataProblem(const char *name)
{
    fprintf(stderr, "pod: hostdata: %s is not where the generator put it\n", name);
    HostDataBad++;
}

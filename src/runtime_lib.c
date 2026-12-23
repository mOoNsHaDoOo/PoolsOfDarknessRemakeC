/* runtime_lib.c - module m5A8D4 ($5A8D4-$5B930) of the original program,
 * runtime part ($5A8D4-$5B12A).
 *
 * The Lattice runtime functions the game calls directly: strcat and
 * strncpy (Lattice names them in the usual way; here StrCat, StrNCpy),
 * BeginIO of a device, exit (the exit handlers) and close of the runtime's
 * file table.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * The arithmetic routines with register arguments, RuntimeExit and its
 * dead epilogue stay in assembler (asm/m5a8d4.asm), see
 * include/runtime_lib.h.  CreatePort, DeletePort, CreateStdIO,
 * DeleteStdIO, CreateExtIO, DeleteExtIO, strcpy, strlen, NewList and the
 * OS library stubs come from the SAS/C libraries; the sound driver of the
 * same module is in src/sound_voices.c.
 */
#include "pod.h"

extern struct ExitHandler *ExitHandlerList;     /* $77FB6 called by RunExitHandlers */
extern void (*ExitCleanupHook)(void);           /* $77FBA called after them, when set */
extern struct Ufb *UfbTable;                    /* $77F98 */
extern int16_t UfbCount;                        /* $73FAE */
extern int16_t RuntimeErrno;                    /* $77FDA error of the last runtime call */

#define EBADF  3                                /* Lattice errno: bad file number */

/* BeginIO is a vector of the device itself, not of a library: the base
 * is the request's io_Device */
void DevBeginIO(void *request);
#ifndef POD_HOST
#pragma libcall DeviceBase DevBeginIO 1e 901
#endif

/*
 * StrCat   [$5a8d6]
 * strcat: appends src to dest; returns dest.
 */
char *StrCat(char *dest, const char *src)
{
    char *to = dest;
    const char *from = src;

    while (*to++ != '\0')
        ;
    to--;
    while ((*to++ = *from++) != '\0')
        ;
    return dest;
}

/*
 * StrNCpy   [$5a8ea]
 * strncpy: copies at most count characters of src to dest and fills the
 * rest of the count with zeros (no zero when src is count characters or
 * longer); returns dest.  A negative count only uses its low word (see
 * COUNT_DOWN).
 */
char *StrNCpy(char *dest, const char *src, int32_t count)
{
    uint32_t left = count;
    char *to = dest;
    char c;

    if (count != 0) {
        for (;;) {
            if (!COUNT_DOWN(left))
                return dest;
            c = *src++;
            *to++ = c;
            if (c == '\0')
                break;
        }
    }
    while (COUNT_DOWN(left))
        *to++ = '\0';
    return dest;
}

/*
 * DoBeginIO   [$5a93e]
 * Starts the request on its device without waiting (BeginIO).
 */
void DoBeginIO(void *request)
{
    struct PodIOStdReq *req = request;
    void *DeviceBase = req->device;

    DevBeginIO(req);
    (void)DeviceBase;   /* read by the #pragma libcall (GCC ignores it) */
}

/*
 * RunExitHandlers   [$5ab88]
 * exit: calls the exit handlers (the list is advanced after each call),
 * then the cleanup hook, and ends the program (RuntimeExit, which does
 * not return).
 */
void RunExitHandlers(int16_t code)
{
    while (ExitHandlerList != NULL) {
        ExitHandlerList->handler();
        ExitHandlerList = ExitHandlerList->next;
    }
    if (ExitCleanupHook != NULL)
        ExitCleanupHook();
    RuntimeExit(code);
}

/*
 * CloseFileDesc   [$5acf2]
 * close: closes the file of entry fd of the file table (not the standard
 * files the CLI lent) and frees the entry; -1 with RuntimeErrno = EBADF
 * for a bad or free entry.
 */
int32_t CloseFileDesc(int16_t fd)
{
    struct Ufb *ufb = &UfbTable[fd];

    if (fd < 0 || fd >= UfbCount || ufb->handle == 0) {
        RuntimeErrno = EBADF;
        return -1;
    }
    if (!(ufb->flags & UFB_NO_CLOSE))
        Close(ufb->handle);
    ufb->handle = 0;
    return 0;
}

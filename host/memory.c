/* memory.c - the memory of the game on the host (docs/PORTING.md).
 *
 * The original keeps addresses in longs, passes them as two words, aligns
 * and compares them as numbers, and writes them into saved records
 * (ADDR_TO_LONG in pod_types.h).  On a 64-bit host this works when every
 * address the game sees lies in one window of 2 GB: the 32-bit form of an
 * address is its distance from the base of the window (NULL is 0), and the
 * address of a number is the base plus the number.  The window holds the
 * executable image (code, data, the string literals and the functions whose
 * addresses the game stores) and the arena reserved here next to it: the
 * stacks of the game and of its tasks (host/runtime.c, host/exec.c) and
 * every AmigaOS object and allocation (AllocMem, screens, ports, ...) come
 * from the arena.  The base is a multiple of 64 KB (the allocation
 * granularity of Windows) below everything, so an offset is aligned as its
 * address is, every offset is positive and none is 0.
 *
 * The image can be anywhere (a PIE on Linux, always on macOS, above 4 GB
 * on Windows): the arena is reserved just below or just above it
 * (host/sysmem.c: mmap or VirtualAlloc at a chosen address), and the
 * start-up fails with a message if the two do not fit one window.  The
 * allocator is a first-fit list of free blocks, merged when freed.
 *
 * exec.library: AllocMem, FreeMem, AvailMem, CopyMem.
 */
#include <stdint.h>
#include <string.h>
#include "host.h"
#include "sysmem.h"

#define ARENA_SIZE   (256UL << 20)
#define ALIGN        16
#define MEMF_CLEAR   0x10000
#define MEMF_CHIP    0x00002
#define MEMF_LARGEST 0x20000
#define CHIP_SIZE    (1UL << 20)        /* the chip memory AvailMem reports */

#define WINDOW_SIZE  ((uintptr_t)1 << 31)
#define GRANULE      ((uintptr_t)1 << 16)       /* the base is a multiple of it */
#define GAP          ((uintptr_t)64 << 20)      /* left free next to the image */
#define STEP         ((uintptr_t)16 << 20)      /* between two tries */

struct Block {
    size_t size;                        /* bytes, header included */
    struct Block *next;                 /* free list (free blocks only) */
};
#define HEADER  ((sizeof(struct Block) + ALIGN - 1) / ALIGN * ALIGN)

static uint8_t *arena;
static struct Block *free_list;
static size_t free_bytes;

uintptr_t HostWindowBase;               /* offset 0 of the window */
static uintptr_t window_end;            /* the end of what is in it */
static uintptr_t image_start, image_end;    /* the program */

/* the arena at `where' (or near it: an mmap hint that the system moved),
 * if the image [start, end) and it fit one window */
static int try_arena(uintptr_t where, uintptr_t start, uintptr_t end)
{
    uintptr_t low, high, base, at;
    void *p;

    if (where < 2 * GRANULE)
        return 0;
    p = HostSysReserve(where, ARENA_SIZE);
    if (p == NULL)
        return 0;
    at = (uintptr_t)p;
    low = at < start ? at : start;
    high = at + ARENA_SIZE > end ? at + ARENA_SIZE : end;
    base = (low & ~(GRANULE - 1)) - GRANULE;
    if (low < 2 * GRANULE || high - base > WINDOW_SIZE) {
        HostSysRelease(p, ARENA_SIZE);
        return 0;
    }
    arena = p;
    HostWindowBase = base;
    window_end = high;
    return 1;
}

void HostMemoryInit(void)
{
    uintptr_t start, end, where;
    int found = 0;

    HostSysImageRange(&start, &end);
    image_start = start;
    image_end = end;
    if (end <= start || end - start > WINDOW_SIZE / 2)
        HostFatal("the program (%p-%p) does not fit the window of the game",
                  (void *)start, (void *)end);
    /* below the image first (above it the heap of the C library grows),
     * then above it, each time a bit farther */
    where = (start & ~(GRANULE - 1)) - GAP - ARENA_SIZE;
    for (; !found && where < start && start - where < WINDOW_SIZE; where -= STEP)
        found = try_arena(where, start, end);
    where = ((end + GRANULE - 1) & ~(GRANULE - 1)) + GAP;
    for (; !found && where - start < WINDOW_SIZE; where += STEP)
        found = try_arena(where, start, end);
    if (!found)
        HostFatal("cannot reserve %lu MB next to the program (%p-%p) in one window of 2 GB",
                  (unsigned long)(ARENA_SIZE >> 20), (void *)start, (void *)end);
    HOST_TRACE("memory: program %p-%p, arena %p, window from %p", (void *)start,
               (void *)end, (void *)arena, (void *)HostWindowBase);
    free_list = (struct Block *)arena;
    free_list->size = ARENA_SIZE;
    free_list->next = NULL;
    free_bytes = ARENA_SIZE;
}

/* the address is in the window (the program or the arena) */
int HostInWindow(const void *p)
{
    return (uintptr_t)p > HostWindowBase && (uintptr_t)p < window_end;
}

/* phase 7: the byte is memory that is there, in the program or in the arena
 * (the window also holds the gaps between them: a sound channel the game
 * left at address 0 plays on into the gap, see host/audio.c) */
int HostMapped(const void *p)
{
    uintptr_t a = (uintptr_t)p;

    return (a >= image_start && a < image_end)
        || (a >= (uintptr_t)arena && a < (uintptr_t)arena + ARENA_SIZE);
}

/* ADDR_TO_LONG and LONG_TO_ADDR of the host (pod_types.h): any 32-bit
 * number goes to an address and back unchanged (the pointers of a record
 * file, counts kept in a pointer) */
int32_t HostAddrToLong(uintptr_t address)
{
    uintptr_t offset;

    if (address == 0)
        return 0;
    offset = address - HostWindowBase;
    if (offset > (uintptr_t)UINT32_MAX)
        HostFatal("the address %p is not in the memory of the game", (void *)address);
    return (int32_t)(uint32_t)offset;
}

uintptr_t HostLongToAddr(uint32_t n)
{
    return n == 0 ? 0 : HostWindowBase + n;
}

void *HostAlloc(size_t size)
{
    struct Block **link, *b, *rest;
    size_t need = HEADER + (size + ALIGN - 1) / ALIGN * ALIGN;

    for (link = &free_list; (b = *link) != NULL; link = &b->next) {
        if (b->size < need)
            continue;
        if (b->size - need >= HEADER + ALIGN) {
            rest = (struct Block *)((uint8_t *)b + need);
            rest->size = b->size - need;
            rest->next = b->next;
            *link = rest;
            b->size = need;
        } else {
            *link = b->next;
        }
        free_bytes -= b->size;
        b->next = NULL;
        memset((uint8_t *)b + HEADER, 0, b->size - HEADER);
        return (uint8_t *)b + HEADER;
    }
    return NULL;
}

void HostFree(void *p)
{
    struct Block *b, **link, *prev = NULL;

    if (p == NULL)
        return;
    b = (struct Block *)((uint8_t *)p - HEADER);
    free_bytes += b->size;
    for (link = &free_list; *link != NULL && *link < b; link = &(*link)->next)
        prev = *link;
    b->next = *link;
    *link = b;
    if (b->next != NULL && (uint8_t *)b + b->size == (uint8_t *)b->next) {
        b->size += b->next->size;
        b->next = b->next->next;
    }
    if (prev != NULL && (uint8_t *)prev + prev->size == (uint8_t *)b) {
        prev->size += b->size;
        prev->next = b->next;
    }
}

size_t HostFreeBytes(void)
{
    return free_bytes;
}

void *AllocMem(uint32_t size, uint32_t requirements)
{
    void *p = HostAlloc(size);          /* always cleared (MEMF_CLEAR or not) */

    HOST_TRACE("AllocMem(%lu, $%lx) = %p", (unsigned long)size,
               (unsigned long)requirements, p);
    return p;
}

void FreeMem(void *memory, uint32_t size)
{
    HOST_TRACE("FreeMem(%p, %lu)", memory, (unsigned long)size);
    HostFree(memory);
}

/* the free memory as an A500 with 1 MB of chip memory would see it (the
 * game sizes its resource area from the largest chip block) */
int32_t AvailMem(uint32_t requirements)
{
    size_t n = free_bytes;

    if ((requirements & MEMF_CHIP) && n > CHIP_SIZE)
        n = CHIP_SIZE;
    else if (n > 8 * CHIP_SIZE)
        n = 8 * CHIP_SIZE;
    HOST_TRACE("AvailMem($%lx) = %lu", (unsigned long)requirements, (unsigned long)n);
    return (int32_t)n;
}

void CopyMem(void *source, void *dest, int32_t size)
{
    memmove(dest, source, (size_t)size);
}

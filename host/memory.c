/* memory.c - the memory of the game on the host (docs/PORTING.md).
 *
 * The original keeps addresses in longs, passes them as two words and so
 * on (ADDR_TO_LONG in pod_types.h).  On a 64-bit host this works when
 * every address the game sees fits in 31 bits: the executable is linked
 * without PIE (its data is below 2 GB), the stack of the game is
 * allocated here (host/runtime.c), and so are all the AmigaOS objects and
 * allocations (AllocMem, screens, ports, ...).  The area is reserved once
 * with MAP_32BIT (Linux); the allocator is a first-fit list of free
 * blocks, merged when freed.
 *
 * exec.library: AllocMem, FreeMem, AvailMem, CopyMem.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include "host.h"

#define ARENA_SIZE   (256UL << 20)
#define ALIGN        16
#define MEMF_CLEAR   0x10000
#define MEMF_CHIP    0x00002
#define MEMF_LARGEST 0x20000
#define CHIP_SIZE    (1UL << 20)        /* the chip memory AvailMem reports */

struct Block {
    size_t size;                        /* bytes, header included */
    struct Block *next;                 /* free list (free blocks only) */
};
#define HEADER  ((sizeof(struct Block) + ALIGN - 1) / ALIGN * ALIGN)

static uint8_t *arena;
static struct Block *free_list;
static size_t free_bytes;

void HostMemoryInit(void)
{
    void *p;

#ifdef MAP_32BIT
    p = mmap(NULL, ARENA_SIZE, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_32BIT, -1, 0);
#else
    p = mmap((void *)0x40000000UL, ARENA_SIZE, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
#endif
    if (p == MAP_FAILED)
        HostFatal("cannot reserve the memory of the game");
    if (!HostIsLow(p) || !HostIsLow((uint8_t *)p + ARENA_SIZE - 1))
        HostFatal("the memory of the game is not below 2 GB (%p)", p);
    if (!HostIsLow((void *)&arena))
        HostFatal("the program must be linked without PIE (data at %p)", (void *)&arena);
    arena = p;
    free_list = (struct Block *)arena;
    free_list->size = ARENA_SIZE;
    free_list->next = NULL;
    free_bytes = ARENA_SIZE;
}

int HostIsLow(const void *p)
{
    return (uintptr_t)p < 0x80000000UL;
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

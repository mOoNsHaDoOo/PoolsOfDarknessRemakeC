/* sysmem.c - the executable image and the reservation of the memory of the
 * game for host/memory.c: Linux and the other ELF systems, macOS, Windows
 * (host/sysmem.h). */
#define _GNU_SOURCE
#include "sysmem.h"

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void HostSysImageRange(uintptr_t *start, uintptr_t *end)
{
    const unsigned char *base = (const unsigned char *)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + dos->e_lfanew);

    *start = (uintptr_t)base;
    *end = (uintptr_t)base + nt->OptionalHeader.SizeOfImage;
}

/* reserved and committed at once (the pages cost nothing until touched);
 * VirtualAlloc with an address takes exactly that place or fails */
void *HostSysReserve(uintptr_t where, size_t size)
{
    void *p = VirtualAlloc((void *)where, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    if (p != NULL && (uintptr_t)p != where) {
        VirtualFree(p, 0, MEM_RELEASE);
        p = NULL;
    }
    return p;
}

void HostSysRelease(void *p, size_t size)
{
    (void)size;
    VirtualFree(p, 0, MEM_RELEASE);
}

#else

#include <sys/mman.h>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach-o/loader.h>

/* the segments of the main executable (image 0 of dyld) with its slide;
 * __PAGEZERO (no access, the first 4 GB) is not part of it */
void HostSysImageRange(uintptr_t *start, uintptr_t *end)
{
    const struct mach_header_64 *mh = (const struct mach_header_64 *)_dyld_get_image_header(0);
    intptr_t slide = _dyld_get_image_vmaddr_slide(0);
    const unsigned char *lc = (const unsigned char *)(mh + 1);
    uint32_t i;

    *start = UINTPTR_MAX;
    *end = 0;
    for (i = 0; i < mh->ncmds; i++) {
        const struct load_command *c = (const struct load_command *)lc;

        if (c->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)lc;

            if (seg->initprot != 0 && seg->vmsize != 0) {
                uintptr_t s = (uintptr_t)(seg->vmaddr + slide);

                if (s < *start)
                    *start = s;
                if (s + seg->vmsize > *end)
                    *end = s + seg->vmsize;
            }
        }
        lc += c->cmdsize;
    }
    if (*start == UINTPTR_MAX)          /* (cannot happen) */
        *start = *end = 0;
}

#else

/* the linker's symbols for the first byte of the image and the end of the
 * BSS (GNU ld and lld, PIE or not) */
extern char __executable_start[], _end[];

void HostSysImageRange(uintptr_t *start, uintptr_t *end)
{
    *start = (uintptr_t)__executable_start;
    *end = (uintptr_t)_end;
}

#endif

/* mmap with the address as a hint: with MAP_FIXED_NOREPLACE (Linux) there
 * or nowhere, never in the place of something else; elsewhere the system
 * may put it at another address (macOS: the first free place from the
 * hint up), which the caller checks */
void *HostSysReserve(uintptr_t where, size_t size)
{
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    void *p;

#ifdef MAP_NORESERVE
    flags |= MAP_NORESERVE;
#endif
#ifdef MAP_FIXED_NOREPLACE
    flags |= MAP_FIXED_NOREPLACE;
#endif
    p = mmap((void *)where, size, PROT_READ | PROT_WRITE, flags, -1, 0);
    if (p == MAP_FAILED)
        return NULL;
#ifdef MAP_FIXED_NOREPLACE
    if ((uintptr_t)p != where) {        /* (a kernel older than 4.17) */
        munmap(p, size);
        return NULL;
    }
#endif
    return p;
}

void HostSysRelease(void *p, size_t size)
{
    munmap(p, size);
}

#endif

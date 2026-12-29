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

/* (the BSD name, where only that one is defined) */
#if !defined(MAP_ANONYMOUS) && defined(MAP_ANON)
#define MAP_ANONYMOUS MAP_ANON
#endif
/* POD_SYSMEM_HINT_ONLY (tests/portable): the address is only a hint, as on
 * macOS, also where MAP_FIXED_NOREPLACE exists, to try that path on Linux */
#if defined(POD_SYSMEM_HINT_ONLY) && defined(MAP_FIXED_NOREPLACE)
#undef MAP_FIXED_NOREPLACE
#endif

#if defined(__APPLE__)
#include <mach-o/ldsyms.h>
#include <mach-o/loader.h>

/* The segments of the main executable.  Its Mach-O header is the
 * linker's symbol _mh_execute_header (an image list index of dyld, as
 * _dyld_get_image_header(0), is not guaranteed to be the executable); the
 * slide is the distance of that header from the address the segment that
 * maps the start of the file (__TEXT) was linked at.  __PAGEZERO (no
 * access: the first 4 GB of a 64-bit process) and any other segment without
 * access are not part of the image. */
void HostSysImageRange(uintptr_t *start, uintptr_t *end)
{
    const struct mach_header_64 *mh = &_mh_execute_header;
    const unsigned char *lc = (const unsigned char *)(mh + 1);
    uintptr_t slide = 0;
    uint32_t i;

    for (i = 0; i < mh->ncmds; i++) {
        const struct load_command *c = (const struct load_command *)lc;

        if (c->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)lc;

            if (seg->fileoff == 0 && seg->filesize != 0)
                slide = (uintptr_t)mh - (uintptr_t)seg->vmaddr;
        }
        lc += c->cmdsize;
    }
    *start = UINTPTR_MAX;
    *end = 0;
    lc = (const unsigned char *)(mh + 1);
    for (i = 0; i < mh->ncmds; i++) {
        const struct load_command *c = (const struct load_command *)lc;

        if (c->cmd == LC_SEGMENT_64) {
            const struct segment_command_64 *seg = (const struct segment_command_64 *)lc;

            if (seg->initprot != 0 && seg->vmsize != 0) {
                uintptr_t s = (uintptr_t)seg->vmaddr + slide;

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
 * may put it at another address, which the caller (host/memory.c) checks
 * and keeps if the window still holds it.  macOS takes the hint when the
 * place is free and otherwise searches upwards from it: a hint below the
 * image (inside __PAGEZERO, the first 4 GB) gives the first free place
 * above, normally just past the image or its libraries.  MAP_FIXED is never
 * used (it would replace what is there); MAP_JIT is not needed (no code is
 * generated); the 16 KB pages of arm64 divide the 64 KB granule, the hints
 * (multiples of 16 MB) and the size of the arena. */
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

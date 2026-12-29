/* test_window.c - the window of the addresses of the game (host/memory.c,
 * host/sysmem.c; docs/PORTING.md, phases 6 and 7) on its own: where the
 * arena goes next to the image, ADDR_TO_LONG and LONG_TO_ADDR at the edges
 * of the window and for NULL, the allocator of the arena.
 *
 * The Makefile builds it as the game is built on each system: without PIE
 * and with PIE on Linux (with PIE the image is above 4 GB, as on macOS),
 * once more with POD_SYSMEM_HINT_ONLY (the address of mmap is only a hint,
 * as on macOS), and for Windows (image at 0x140000000 with ASLR).
 */
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "host.h"
#include "sysmem.h"
#if defined(POD_SYSMEM_HINT_ONLY) && !defined(_WIN32)
#include <sys/mman.h>
#endif

/* ---- what host/memory.c needs of host/main.c */
int HostTraceOn;
static jmp_buf fatal_jump;
static int fatal_armed, fatal_count;

void HostTrace(const char *fmt, ...)
{
    (void)fmt;
}

void HostFatal(const char *fmt, ...)
{
    fatal_count++;
    if (fatal_armed)
        longjmp(fatal_jump, 1);
    fprintf(stderr, "test_window: HostFatal: %s\n", fmt);
    exit(3);
}

/* things of the image: code, data, BSS, a string literal */
static int image_data = 42;
static char image_bss[4096];
static const char *image_text = "window";

static int image_function(void)
{
    return image_data;
}

/* the address at offset n of the window, without touching it */
static uintptr_t at(uint32_t n)
{
    return HostWindowBase + n;
}

/* ADDR_TO_LONG of an address outside the window stops the program */
static int fatal_for(uintptr_t address)
{
    volatile int before = fatal_count;

    fatal_armed = 1;
    if (setjmp(fatal_jump) == 0)
        (void)ADDR_TO_LONG(address);
    fatal_armed = 0;
    return fatal_count == before + 1;
}

static void check_address(const void *p, const char *what)
{
    int32_t n = ADDR_TO_LONG(p);

    if (!HostInWindow(p) || n <= 0 || LONG_TO_ADDR(const void *, n) != p
        || ((uintptr_t)p & 0xffff) != ((uint32_t)n & 0xffff)) {
        fprintf(stderr, "test_window: %s %p (offset 0x%lx) is not in the window as it must\n",
                what, p, (unsigned long)(uint32_t)n);
        CHECK(0);
    } else {
        CHECK(1);
    }
}

int main(void)
{
    static const uint32_t edges[] = {
        1, 2, 3, 0xf, 0x10, 0xffff, 0x10000, 0x10001, 0x7ffffffe, 0x7fffffff,
        0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu
    };
    uintptr_t start, end;
    size_t free0;
    uint8_t *p, *q, *big;
    int32_t prev;
    unsigned i;

#if defined(POD_SYSMEM_HINT_ONLY) && !defined(_WIN32)
    /* the address of mmap is only a hint (host/sysmem.c, as on macOS): the
     * 512 MB below the image taken first, so that the first tries of
     * host/memory.c land elsewhere and must be checked and given back */
    HostSysImageRange(&start, &end);
    {
        uintptr_t block = (start & ~(uintptr_t)0xffff) - ((uintptr_t)512 << 20);
        void *p0 = mmap((void *)block, (uintptr_t)512 << 20, PROT_NONE,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

        CHECK(p0 != MAP_FAILED);
        printf("test_window: hint only, %p-%p taken before the start\n", p0,
               (void *)((uintptr_t)p0 + ((uintptr_t)512 << 20)));
    }
#endif
    HostMemoryInit();
    HostSysImageRange(&start, &end);
    printf("test_window: image %p-%p, window from %p\n", (void *)start, (void *)end,
           (void *)HostWindowBase);

    /* the base: a multiple of 64 KB below everything, the window 2 GB */
    CHECK_EQ(HostWindowBase & 0xffff, 0);
    CHECK(HostWindowBase < start);
    CHECK(end - HostWindowBase <= ((uintptr_t)1 << 31));
    CHECK(start - HostWindowBase >= 0x10000);

    /* NULL is 0 both ways */
    CHECK_EQ(ADDR_TO_LONG(NULL), 0);
    CHECK_EQ(ADDR_TO_ULONG(NULL), 0);
    CHECK(LONG_TO_ADDR(void *, 0) == NULL);

    /* the image */
    check_address((const void *)start, "the first byte of the image");
    check_address((const void *)(end - 1), "the last byte of the image");
    check_address((const void *)(uintptr_t)image_function, "a function");
    check_address(&image_data, "a variable");
    check_address(&image_bss[sizeof(image_bss) - 1], "the BSS");
    check_address(image_text, "a string literal");
    check_address(&HostWindowBase, "a variable of host/memory.c");
    CHECK_EQ(LONG_TO_ADDR(int (*)(void), ADDR_TO_LONG((uintptr_t)image_function))(), 42);

    /* the arena: aligned, cleared, in the window, positive offsets */
    free0 = HostFreeBytes();
    CHECK_EQ(free0, 256UL << 20);
    p = HostAlloc(100);
    q = HostAlloc(1000);
    CHECK(p != NULL && q != NULL);
    CHECK_EQ((uintptr_t)p & 15, 0);
    CHECK_EQ((uintptr_t)q & 15, 0);
    check_address(p, "an allocation");
    check_address(q + 999, "the end of an allocation");
    for (i = 0; i < 1000; i++)
        if (q[i] != 0)
            break;
    CHECK_EQ(i, 1000);
    /* (almost) all of the arena at once, then its last byte */
    {
        size_t big_size = HostFreeBytes() - 64;

        big = HostAlloc(big_size);
        CHECK(big != NULL);
        if (big != NULL) {
            check_address(big, "a large allocation");
            check_address(big + big_size - 1, "the end of the arena");
        }
    }
    CHECK(HostAlloc(1 << 20) == NULL);
    HostFree(big);
    HostFree(p);
    memset(q, 0x5a, 1000);
    HostFree(q);
    CHECK_EQ(HostFreeBytes(), free0);
    p = HostAlloc(1000);                /* cleared again */
    CHECK(p != NULL && p[500] == 0);
    HostFree(p);
    /* AvailMem as an A500 would see it */
    CHECK_EQ(AvailMem(0x00002), 1UL << 20);
    CHECK_EQ(AvailMem(0), 8UL << 20);

    /* any 32-bit number goes to an address and back */
    for (i = 0; i < sizeof(edges) / sizeof(edges[0]); i++) {
        CHECK_EQ(ADDR_TO_ULONG(LONG_TO_ADDR(void *, edges[i])), edges[i]);
        CHECK_EQ(LONG_TO_ADDR(uintptr_t, edges[i]), at(edges[i]));
    }
    for (i = 0; i < 100000; i++) {
        uint32_t n = test_rand();

        if (ADDR_TO_ULONG(LONG_TO_ADDR(void *, n)) != n) {
            CHECK_EQ(ADDR_TO_ULONG(LONG_TO_ADDR(void *, n)), n);
            break;
        }
    }
    CHECK(1);
    /* the offsets keep the order and the differences of the addresses */
    prev = ADDR_TO_LONG(start);
    for (i = 1; i <= 64; i++) {
        uintptr_t a = start + (end - start) * i / 64 - 1;
        int32_t n = ADDR_TO_LONG(a);

        CHECK(n > prev || i == 1);
        CHECK_EQ((uintptr_t)n - (uintptr_t)ADDR_TO_LONG(start), a - start);
        prev = n;
    }

    /* outside the window: below the base, 4 GB above it */
    CHECK(fatal_for(HostWindowBase - 16));
    CHECK(fatal_for(HostWindowBase + ((uintptr_t)1 << 32)));
    CHECK(fatal_for(HostWindowBase + ((uintptr_t)1 << 32) + 0x1000));
    CHECK(!HostInWindow((void *)(HostWindowBase + ((uintptr_t)1 << 31) + 16)));
    CHECK(!HostInWindow(NULL));

    return test_done("test_window");
}

/* init_block_memory.c - module m50c20 ($50C20-$50D3A) of the original
 * program.
 *
 * The memory area of the resources ("FAR memory"): one block allocated at
 * the start, as large as the free memory allows between a minimum and a
 * maximum, where the resource groups are kept one after the other.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"
#include "pod_amiga.h"

#define KEEP_FREE        0xa000         /* memory left to the system */
#define MEMF_LARGEST     0x20000


extern __far char MsgNoFarMemory[];             /* $50D20 */

/*
 * MinLong   [$50c20]
 * The smaller of two signed longs.
 */
int32_t MinLong(int32_t a, int32_t b)
{
    return (a > b) ? b : a;
}

/*
 * MaxLong   [$50c3c]
 * The larger of two signed longs.
 */
int32_t MaxLong(int32_t a, int32_t b)
{
    return (a < b) ? b : a;
}

/*
 * InitBlockMemory   [$50c58]
 * Allocates the resource area: the largest free chip memory block less
 * 40K, at least min_kb and at most max_kb kilobytes (min_kb when that
 * fails; an error when even that fails or the area is below min_kb).
 */
void InitBlockMemory(int16_t min_kb, int16_t max_kb)
{
    int32_t size, max_size;
    uint8_t *area;

    ResourceGroupCount = 0;
    SetMem(ResourceIndex, sizeof(ResourceIndex), -1);
    SetMem(ResourceGroupNames, sizeof(ResourceGroupNames), 0);
    max_size = (int32_t)max_kb << 10;
    size = MaxLong((int32_t)min_kb << 10, AvailMem(MEMF_LARGEST | MEMF_CHIP) - KEEP_FREE);
    size = MinLong(size, max_size);
    area = AllocMem(size, MEMF_CHIP);
    if (area == NULL) {
        size = (int32_t)min_kb << 10;
        area = AllocMem(size, MEMF_CHIP);
    }
    ResourceMemEnd = area + size;
    ResourceTable[0] = area;
    if (area == NULL || ((int32_t)min_kb << 10) > size)
        ShowError(MsgNoFarMemory);
    ResourceMinFree = size;
    MemoryPurgeCount = 0;
    GroupPurgeCount = 0;
    PeakResourceGroups = 0;
}

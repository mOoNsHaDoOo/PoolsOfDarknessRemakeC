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

#define GROUP_NAME_SIZE  14
#define KEEP_FREE        0xa000         /* memory left to the system */
#define MEMF_CHIP        2
#define MEMF_LARGEST     0x20000

extern uint8_t ResourceIndex[RESOURCE_IDS];       /* $77DF0 group of each id ($FF: none) */
extern uint8_t *ResourceTable[RESOURCE_IDS + 1];  /* $77E20 start of each group, end of the last */
extern int16_t  ResourceGroupCount;                /* $752BA */
extern char  ResourceGroupNames[RESOURCE_IDS][GROUP_NAME_SIZE];  /* $752EC */
extern uint8_t *ResourceMemEnd;                   /* $752B6 */
extern int32_t  ResourceMinFree;                   /* $752B2 least room left so far */
extern int16_t  MemoryPurgeCount;                  /* $752AC */
extern int16_t  GroupPurgeCount;                   /* $752AE */
extern int16_t  PeakResourceGroups;                /* $752B0 */

extern __far char MsgNoFarMemory[];             /* $50D20 */

/*
 * MinLong   [$50c20]
 */
int32_t MinLong(int32_t a, int32_t b)
{
    return (a > b) ? b : a;
}

/*
 * MaxLong   [$50c3c]
 */
int32_t MaxLong(int32_t a, int32_t b)
{
    return (a < b) ? b : a;
}

/*
 * InitBlockMemory   [$50c58]
 * Allocates the resource area: the free chip memory less 40K, at least
 * min_kb and at most max_kb kilobytes (min_kb when that fails).
 */
void InitBlockMemory(int16_t min_kb, int16_t max_kb)
{
    int32_t size, max_size;
    uint8_t *area;

    ResourceGroupCount = 0;
    SetMem(ResourceIndex, sizeof(ResourceIndex), -1);
    SetMem((uint8_t *)ResourceGroupNames, sizeof(ResourceGroupNames), 0);
    max_size = (int32_t)max_kb << 10;
    size = MaxLong((int32_t)min_kb << 10, AvailMem(MEMF_LARGEST | MEMF_CHIP) - KEEP_FREE);
    size = MinLong(size, max_size);
    area = (uint8_t *)AllocMem(size, MEMF_CHIP);
    if (area == NULL) {
        size = (int32_t)min_kb << 10;
        area = (uint8_t *)AllocMem(size, MEMF_CHIP);
    }
    ResourceMemEnd = area + size;
    ResourceTable[0] = area;
    if (area == NULL || ((int32_t)min_kb << 10) > size)
        ShowError((int32_t)MsgNoFarMemory);
    ResourceMinFree = size;
    MemoryPurgeCount = 0;
    GroupPurgeCount = 0;
    PeakResourceGroups = 0;
}

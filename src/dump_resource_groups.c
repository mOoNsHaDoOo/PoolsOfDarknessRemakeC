/* dump_resource_groups.c - module m50f04 ($50F04-$51194) of the original
 * program.
 *
 * Appending to the last resource group, and the debugging dump of the
 * groups shown when the resource area is full.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

#define GROUP_NAME_SIZE  14
#define DUMP_X           0x1f40         /* virtual coordinates */
#define DUMP_INDEX_X     0x1fcc
#define DUMP_TOTALS_Y    0x1f9c
#define ROW(n)           (0x1f40 + (n) * 4)
#define WHITE            0x0f

extern uint8_t ResourceIndex[RESOURCE_IDS];       /* $77DF0 */
extern uint8_t *ResourceTable[RESOURCE_IDS + 1];  /* $77E20 */
extern int16_t  ResourceGroupCount;                /* $752BA */
extern uint8_t ResourceGroupOrder[RESOURCE_IDS];  /* $752BC */
extern char  ResourceGroupNames[RESOURCE_IDS][GROUP_NAME_SIZE];  /* $752EC */
extern uint8_t *ResourceMemEnd;                   /* $752B6 */
extern int32_t  ResourceMinFree;                   /* $752B2 */
extern int16_t  MemoryPurgeCount;                  /* $752AC */
extern int16_t  GroupPurgeCount;                   /* $752AE */
extern int16_t  PeakResourceGroups;                /* $752B0 */

extern __far char FmtDumpGroup[];               /* $5112A */
extern __far char FmtDumpFreeGroup[];           /* $51142 */
extern __far char FmtDumpIndex[];               /* $51159 */
extern __far char FmtDumpTotals[];              /* $51161 */
extern __far char FmtDumpNeed[];                /* $51182 */

/*
 * AppendToLastGroup   [$50f04]
 * Grows the last group by 'length' bytes and copies 'source' there
 * (length + 1 bytes: the terminating NUL of a string).  Returns 1, or 0
 * without room.
 */
int32_t AppendToLastGroup(int32_t source, int16_t length)
{
    int32_t old_size;

    old_size = ResourceTable[ResourceGroupCount] - ResourceTable[ResourceGroupCount - 1];
    if (!GrowLastGroup(length))
        return 0;
    MoveMem((uint8_t *)source, ResourceTable[ResourceGroupCount - 1] + old_size, length + 1);
    return 1;
}

/*
 * DumpResourceGroups   [$50f72]
 * Lists the groups (by resource id, then those no id uses), the index
 * and order tables and the totals on the screen, then an error with the
 * memory needed.
 */
void DumpResourceGroups(int32_t need)
{
    uint8_t listed[RESOURCE_IDS];
    int16_t row, i;
    int32_t total, size;

    SelectDrawBuffer(1);
    row = 0;
    total = 0;
    for (i = 0; i < RESOURCE_IDS; i++)
        listed[i] = 0;
    for (i = 0; i < RESOURCE_IDS; i++) {
        if (ResourceIndex[i] & 0x80)
            continue;
        size = ResourceSize(i);
        PrintAtColour(ROW(row), DUMP_X, WHITE, (int32_t)FmtDumpGroup, i, (int16_t)(int8_t)ResourceIndex[i],
                      size, ResourceGroupNames[(int8_t)ResourceIndex[i]]);
        row++;
        listed[(int8_t)ResourceIndex[i]] = 1;
        total += ResourceSize(i);
    }
    for (i = 0; i < ResourceGroupCount; i++) {
        if (listed[i])
            continue;
        PrintAtColour(ROW(row), DUMP_X, WHITE, (int32_t)FmtDumpFreeGroup, i,
                      ResourceTable[i + 1] - ResourceTable[i], ResourceGroupNames[i]);
        row++;
    }
    for (i = 0; i < RESOURCE_IDS; i++)
        PrintAtColour(ROW(i), DUMP_INDEX_X, WHITE, (int32_t)FmtDumpIndex,
                      ResourceIndex[i] & 0xff, ResourceGroupOrder[i] & 0xff);
    size = ResourceSize(RES_AREA_SIZE) - ResourceMinFree;
    PrintAtColour(DUMP_TOTALS_Y, DUMP_X, WHITE, (int32_t)FmtDumpTotals, PeakResourceGroups,
                  RESOURCE_IDS, size, GroupPurgeCount, MemoryPurgeCount);
    ShowError((int32_t)FmtDumpNeed, ResourceGroupCount, need, total,
              ResourceMemEnd - ResourceTable[0]);
}

/* ensure_far_memory.c - module m51194 ($51194-$511F0) of the original
 * program.
 *
 * Room in the resource area, purging the groups not used recently.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern uint8_t *ResourceTable[RESOURCE_IDS + 1];  /* $77E20 */
extern int16_t  ResourceGroupCount;                /* $752BA */
extern uint8_t *ResourceMemEnd;                   /* $752B6 */

extern __far char MsgOutOfFarMemory[];          /* $511DC */

/*
 * EnsureFarMemory   [$51194]
 * Makes room for 'need' bytes after the last group, purging groups;
 * when nothing more can go, shows the error and the dump of the groups
 * and returns 0.
 */
int8_t EnsureFarMemory(int32_t need)
{
    while (ResourceMemEnd - ResourceTable[ResourceGroupCount] < need) {
        if (!PurgeResourceGroup(0)) {
            ShowError((int32_t)MsgOutOfFarMemory);
            DumpResourceGroups(need);
            return 0;
        }
    }
    return 1;
}

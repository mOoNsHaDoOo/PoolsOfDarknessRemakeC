/* setup_resource_group.c - module m50d3a ($50D3A-$50F04) of the original
 * program.
 *
 * Resource groups: each file loaded into the resource area is a group,
 * named after the file; a resource id points to a group.  The groups are
 * also kept in order of use (ResourceGroupOrder, most recent first) for
 * PurgeResourceGroup.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

#define GROUP_NAME_SIZE  14
#define NO_GROUP         0xff

extern uint8_t ResourceIndex[RESOURCE_IDS];       /* $77DF0 */
extern uint8_t *ResourceTable[RESOURCE_IDS + 1];  /* $77E20 */
extern int16_t  ResourceGroupCount;                /* $752BA */
extern uint8_t ResourceGroupOrder[RESOURCE_IDS];  /* $752BC most recently used first */
extern char  ResourceGroupNames[RESOURCE_IDS][GROUP_NAME_SIZE];  /* $752EC */
extern uint8_t *ResourceMemEnd;                   /* $752B6 */
extern int16_t  PeakResourceGroups;                /* $752B0 */

extern __far char FmtInvalidGroup[];            /* $50EBA */
extern __far char FmtGroupInUse[];              /* $50ECD */
extern __far char MsgTooManyGroups[];           /* $50EE6 */

/*
 * FreeBlockMemory   [$50d3a]
 * Gives the resource area back to the system.
 */
void FreeBlockMemory(void)
{
    ResetResources(NULL);
    FreeMem((int32_t)ResourceTable[0], ResourceMemEnd - ResourceTable[0]);
}

/*
 * SetupResourceGroup   [$50d58]
 * Points resource 'id' to the group of file 'name': an existing group
 * (returns 1, nothing to load) or a new empty one at the end (returns 0:
 * the caller loads the file into it).
 */
int8_t SetupResourceGroup(int32_t name, int16_t id)
{
    char base[79];
    int16_t g;

    FilePartOf((uint8_t *)name, (int32_t)base);
    base[GROUP_NAME_SIZE - 1] = 0;
    if (id < 0 || id >= RESOURCE_IDS)
        ShowError((int32_t)FmtInvalidGroup, id);
    if (!(ResourceIndex[id] & 0x80))
        ShowError((int32_t)FmtGroupInUse, id, ResourceGroupNames[(int8_t)ResourceIndex[id]]);
    for (g = 0; g < ResourceGroupCount; g++) {
        if (StringsEqualNoCase((uint8_t *)ResourceGroupNames[g], (uint8_t *)base)) {
            /* already loaded: now the most recently used */
            ResourceIndex[id] = (uint8_t)g;
            MoveMem(ResourceGroupOrder, &ResourceGroupOrder[1],
                    FindByteIndex(ResourceGroupOrder, ResourceGroupCount, g));
            ResourceGroupOrder[0] = (uint8_t)g;
            return 1;
        }
    }
    if (ResourceGroupCount >= RESOURCE_IDS && !PurgeResourceGroup(1)) {
        ShowError((int32_t)MsgTooManyGroups);
        return 1;
    }
    strcpy(ResourceGroupNames[ResourceGroupCount], base);
    ResourceIndex[id] = (uint8_t)ResourceGroupCount;
    MoveMem(ResourceGroupOrder, &ResourceGroupOrder[1], ResourceGroupCount);
    ResourceGroupOrder[0] = (uint8_t)ResourceGroupCount;
    ResourceGroupCount++;
    ResourceTable[ResourceGroupCount] = ResourceTable[ResourceGroupCount - 1];
    PeakResourceGroups = MaxWord(PeakResourceGroups, ResourceGroupCount);
    return 0;
}

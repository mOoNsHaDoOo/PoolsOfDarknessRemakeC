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
    FreeMem(ResourceTable[0], ResourceMemEnd - ResourceTable[0]);
}

/*
 * SetupResourceGroup   [$50d58]
 * Points resource 'id' to the group of file 'name': an existing group
 * (returns 1, nothing to load) or a new empty one at the end (returns 0:
 * the caller loads the file into it).
 */
int8_t SetupResourceGroup(char *name, int16_t id)
{
    char base[FILE_NAME_SIZE];
    int16_t group;

    FilePartOf(name, base);
    base[GROUP_NAME_SIZE - 1] = 0;
    if (id < 0 || id >= RESOURCE_IDS)
        ShowError(FmtInvalidGroup, id);
    if (!(ResourceIndex[id] & NOT_LOADED))
        ShowError(FmtGroupInUse, id, ResourceGroupNames[ResourceIndex[id]]);
    for (group = 0; group < ResourceGroupCount; group++) {
        if (StringsEqualNoCase(ResourceGroupNames[group], base)) {
            /* already loaded: now the most recently used */
            ResourceIndex[id] = (int8_t)group;
            MoveMem(ResourceGroupOrder, &ResourceGroupOrder[1],
                    FindByteIndex(ResourceGroupOrder, ResourceGroupCount, group));
            ResourceGroupOrder[0] = (int8_t)group;
            return 1;
        }
    }
    if (ResourceGroupCount >= RESOURCE_IDS && !PurgeResourceGroup(1)) {
        ShowError(MsgTooManyGroups);
        return 1;
    }
    strcpy(ResourceGroupNames[ResourceGroupCount], base);
    ResourceIndex[id] = (int8_t)ResourceGroupCount;
    MoveMem(ResourceGroupOrder, &ResourceGroupOrder[1], ResourceGroupCount);
    ResourceGroupOrder[0] = (int8_t)ResourceGroupCount;
    ResourceGroupCount++;
    ResourceTable[ResourceGroupCount] = ResourceTable[ResourceGroupCount - 1];
    PeakResourceGroups = MaxWord(PeakResourceGroups, ResourceGroupCount);
    return 0;
}

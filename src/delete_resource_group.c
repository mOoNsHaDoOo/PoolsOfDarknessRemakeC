/* delete_resource_group.c - module m516d2 ($516D2-$51952) of the original
 * program.
 *
 * Resource groups: the loaded files share one memory area, cut into groups
 * one after the other.  ResourceTable[g] is where group g starts (and
 * ResourceTable[g + 1] where it ends), ResourceGroupNames[g] its file name;
 * ResourceIndex maps the 48 resource ids to a group ($FF = not loaded) and
 * ResourceGroupOrder lists the groups from the most to the least recently
 * used (SetupResourceGroup puts a group used at its front).  Here: deleting a group (the groups
 * after it slide down), purging one when memory runs out, and the check of a resource id.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgInvalidGroup[];              /* $51914 */
extern __far char MsgGroupNotLoaded[];            /* $5192E */

/*
 * ResourceMoveBytes   [$516d2]
 * Moves count bytes of the resource area from src to dst.
 */
void ResourceMoveBytes(void *src, void *dst, int32_t count)
{
    MoveMemLong(src, dst, count);
}

/*
 * DeleteResourceGroup   [$516e8]
 * Frees a group: the ids that pointed to it become unloaded, the groups
 * after it move down by one (data, start address and name).
 */
void DeleteResourceGroup(int16_t group)
{
    int16_t i;
    int32_t size;

    for (i = 0; i < RESOURCE_IDS; i++) {
        if (ResourceIndex[i] == group)
            ResourceIndex[i] = NO_GROUP;
        else if (ResourceIndex[i] > group)
            ResourceIndex[i]--;
        if (i < ResourceGroupCount) {
            /* the group leaves the use order; the entry that slides into
             * place i is then renumbered too */
            if (ResourceGroupOrder[i] == group)
                MoveMem(&ResourceGroupOrder[i + 1], &ResourceGroupOrder[i],
                        ResourceGroupCount - i - 1);
            if (ResourceGroupOrder[i] > group)
                ResourceGroupOrder[i]--;
        }
    }
    ResourceGroupCount--;
    for (i = group; i < ResourceGroupCount; i++) {
        size = ResourceTable[i + 2] - ResourceTable[i + 1];
        ResourceMoveBytes(ResourceTable[i + 1], ResourceTable[i], size);
        ResourceTable[i + 1] = ResourceTable[i] + size;
        strcpy(ResourceGroupNames[i], ResourceGroupNames[i + 1]);
    }
    ResourceGroupNames[ResourceGroupCount][0] = '\0';
}

/*
 * PurgeResourceGroup   [$51834]
 * Memory is short: deletes a group that no resource id uses any more.
 * Two times out of three the groups are tried from the last one down,
 * otherwise in the order of use, the least recently used first (the
 * list, most recent first, is walked from its end).  for_group says who asked (only counted).
 * Returns 1 if a group was deleted.
 */
int8_t PurgeResourceGroup(int16_t for_group)
{
    int16_t i;

    if ((int8_t)for_group)
        GroupPurgeCount++;
    else
        MemoryPurgeCount++;
    if (RandomBelow(3) != 0) {
        for (i = ResourceGroupCount - 1; i >= 0; i--) {
            if (FindByteIndex(ResourceIndex, RESOURCE_IDS, i) >= RESOURCE_IDS) {
                DeleteResourceGroup(i);
                return 1;
            }
        }
    } else {
        for (i = ResourceGroupCount - 1; i >= 0; i--) {
            if (FindByteIndex(ResourceIndex, RESOURCE_IDS, ResourceGroupOrder[i])
                    >= RESOURCE_IDS) {
                DeleteResourceGroup(ResourceGroupOrder[i]);
                return 1;
            }
        }
    }
    return 0;
}

/*
 * CheckResourceId   [$518d4]
 * Shows an error (ShowError: the player may quit there) if id is out of
 * range or not loaded; an id out of range is still used to index
 * ResourceIndex for the second check.
 */
void CheckResourceId(int16_t id)
{
    if (id < 0 || id >= RESOURCE_IDS)
        ShowError(MsgInvalidGroup, id);
    if (ResourceIndex[id] & NOT_LOADED)
        ShowError(MsgGroupNotLoaded, id);
}

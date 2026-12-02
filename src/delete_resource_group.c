/* delete_resource_group.c - module m516d2 ($516D2-$51952) of the original
 * program.
 *
 * Resource groups: the loaded files share one memory area, cut into groups
 * one after the other.  ResourceTable[g] is where group g starts (and
 * ResourceTable[g + 1] where it ends), ResourceGroupNames[g] its file name;
 * ResourceIndex maps the 48 resource ids to a group ($FF = not loaded) and
 * ResourceGroupOrder lists the groups from the least to the most recently
 * used.  Here: deleting a group (the groups after it slide down), purging
 * one when memory runs out, and the check of a resource id.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define RESOURCE_IDS      48    /* entries of ResourceIndex */
#define GROUP_NAME_SIZE   14    /* bytes of a ResourceGroupNames entry */
#define NOT_LOADED        0x80  /* bit 7 of a ResourceIndex entry */

extern int8_t  ResourceIndex[RESOURCE_IDS];         /* $77DF0 id -> group */
extern uint8_t *ResourceTable[];                    /* $77E20 group start addresses */
extern int16_t  ResourceGroupCount;                  /* $752BA groups in use */
extern int8_t  ResourceGroupOrder[RESOURCE_IDS];    /* $752BC groups, least recently used first */
extern char  ResourceGroupNames[][GROUP_NAME_SIZE]; /* $752EC */
extern int16_t  MemoryPurgeCount;                    /* $752AC */
extern int16_t  GroupPurgeCount;                     /* $752AE */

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
            ResourceIndex[i] = -1;
        else if (ResourceIndex[i] > group)
            ResourceIndex[i]--;
        if (i < ResourceGroupCount) {
            /* the group leaves the use order; the entry that slides into
             * place i is then renumbered too */
            if (ResourceGroupOrder[i] == group)
                MoveMem((uint8_t *)&ResourceGroupOrder[i + 1], (uint8_t *)&ResourceGroupOrder[i],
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
 * otherwise in the order of use, most recent first (sic: the list is
 * walked backwards).  for_group says who asked (only counted).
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
            if (FindByteIndex((uint8_t *)ResourceIndex, RESOURCE_IDS, i) >= RESOURCE_IDS) {
                DeleteResourceGroup(i);
                return 1;
            }
        }
    } else {
        for (i = ResourceGroupCount - 1; i >= 0; i--) {
            if (FindByteIndex((uint8_t *)ResourceIndex, RESOURCE_IDS, ResourceGroupOrder[i])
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
 * Stops with an error if id is out of range or not loaded.
 */
void CheckResourceId(int16_t id)
{
    if (id < 0 || id >= RESOURCE_IDS)
        ShowError((int32_t)MsgInvalidGroup, id);
    if (ResourceIndex[id] & NOT_LOADED)
        ShowError((int32_t)MsgGroupNotLoaded, id);
}

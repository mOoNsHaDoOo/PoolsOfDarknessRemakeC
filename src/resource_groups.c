/* resource_groups.c - module m511f0 ($511F0-$516D2) of the original
 * program.
 *
 * The resources in the resource area: each id (0..47) points to a group
 * (ResourceIndex); the groups lie one after the other, ResourceTable
 * giving where each starts (and where the last ends).  Growing the last
 * group, dropping it, reading a file into it, address and size of a
 * resource, resizing a group (the following ones move) and inserting or
 * deleting bytes inside one.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

extern __far char FmtInvalidOffset[];           /* $5169E */
extern __far char FmtBadLength[];               /* $516BA */

#define LAST_GROUP_SIZE  (ResourceTable[ResourceGroupCount] - ResourceTable[ResourceGroupCount - 1])

/* keeps the least room ever left in the area */
static void note_min_free(void)
{
    if (ResourceSize(RES_FREE_SIZE) < ResourceMinFree)
        ResourceMinFree = ResourceSize(RES_FREE_SIZE);
}

/*
 * GrowLastGroup   [$511f0]
 * Adds 'bytes' to the last group; 0 without room.
 */
int8_t GrowLastGroup(int32_t bytes)
{
    if (!EnsureFarMemory(bytes))
        return 0;
    ResourceTable[ResourceGroupCount] += bytes;
    note_min_free();
    return 1;
}

/*
 * DropLastGroup   [$5124e]
 * Removes the last group: the ids pointing to it are freed, it leaves the
 * order list (from the front: it was the most recent).
 */
void DropLastGroup(void)
{
    int16_t id;

    ResourceGroupCount--;
    id = 0;
    do {
        if (ResourceIndex[id] == ResourceGroupCount)
            ResourceIndex[id] = NO_GROUP;
        id++;
    } while (id < RESOURCE_IDS);
    MoveMem(&ResourceGroupOrder[1], ResourceGroupOrder, ResourceGroupCount);
}

/*
 * FreeResource   [$51294]
 * The id no longer points to a group (the group stays loaded); returns
 * the id.
 */
int16_t FreeResource(int16_t id)
{
    ResourceIndex[id] = NO_GROUP;
    return id;
}

/*
 * ResetResources   [$512a4]
 * NULL: forgets all the groups; otherwise deletes the groups of file
 * 'name'.
 */
void ResetResources(char *name)
{
    char base[FILE_NAME_SIZE];
    int16_t group;

    if (name == NULL) {
        ResourceGroupCount = 0;
        SetMem(ResourceIndex, sizeof(ResourceIndex), NO_GROUP);
        return;
    }
    FilePartOf(name, base);
    base[GROUP_NAME_SIZE - 1] = 0;
    for (group = 0; group < ResourceGroupCount; group++) {
        if (StringsEqualNoCase(ResourceGroupNames[group], base))
            DeleteResourceGroup(group--);
    }
}

/*
 * ReadRestIntoGroup   [$51318]
 * LoadFromDisk callback: the rest of the file into the last group.
 */
int16_t ReadRestIntoGroup(int16_t file)
{
    return ReadFileIntoGroup(file, -1);
}

/*
 * ReadFileIntoGroup   [$51328]
 * Reads 'size' bytes of the file (-1: up to the end) at the end of the
 * last group, grown by that much (rounded to even).  Returns 1 when read.
 */
int8_t ReadFileIntoGroup(int16_t file, int32_t size)
{
    int32_t here, end, old_size;

    if (size < 0) {
        if ((here = FileSeek(file, 0, SEEK_FROM_CURRENT)) < 0
            || (end = FileSeek(file, 0, SEEK_FROM_END)) < 0
            || FileSeek(file, here, SEEK_FROM_START) < 0)
            return 0;
        size = end - here;
    }
    old_size = LAST_GROUP_SIZE;
    if (!GrowLastGroup(size + ((size & 1) ? 1 : 0)))
        return 0;
    return (int8_t)(FileReadLong(file, (ResourceTable[ResourceGroupCount - 1] + old_size), size)
                           == size);
}

/*
 * LoadResourceFile   [$513ea]
 * Resource 'id' becomes file 'name' of disk 'disk', loaded unless it
 * already is.
 * Never called by the game (docs/UNUSED.md).
 */
void LoadResourceFile(int16_t disk, char *name, int16_t id)
{
    if (!SetupResourceGroup(name, id))
        LoadFromDisk((int8_t)disk, name, FILE_READ, FUNCTION_AS(FileCallback, ReadRestIntoGroup));
}

/*
 * ResourceAddr   [$51420]
 * Address of resource 'id' (checked).
 */
uint8_t *ResourceAddr(int16_t id)
{
    CheckResourceId(id);
    return ResourceTable[ResourceIndex[id]];
}

/*
 * ResourceSize   [$5144c]
 * Size of resource 'id' (0: none); RES_FREE_SIZE: the room not used by
 * groups some id points to; RES_AREA_SIZE: the whole area.
 */
int32_t ResourceSize(int16_t id)
{
    int32_t size;
    int16_t group;

    if (id < 0) {
        size = ResourceMemEnd - ResourceTable[0];
        if (id != RES_AREA_SIZE) {
            for (group = 0; group < ResourceGroupCount; group++) {
                if (FindByteIndex(ResourceIndex, RESOURCE_IDS, group) < RESOURCE_IDS)
                    size -= ResourceTable[group + 1] - ResourceTable[group];
            }
        }
        return size;
    }
    if (id >= RESOURCE_IDS || (ResourceIndex[id] & NOT_LOADED))
        return 0;
    return ResourceTable[ResourceIndex[id] + 1] - ResourceTable[ResourceIndex[id]];
}

/*
 * ResizeResourceGroup   [$514fc]
 * Grows (or shrinks, never below 0) the group of resource 'id' by 'delta'
 * bytes at its end; the following groups move.  Returns 0 without room.
 */
int32_t ResizeResourceGroup(int16_t id, int32_t delta)
{
    int16_t group;

    if (ResourceSize(id) < -delta)
        delta = -ResourceSize(id);
    if (delta != 0) {
        if (delta > 0 && !EnsureFarMemory(delta))
            return 0;
        group = ResourceIndex[id] + 1;
        if (group < ResourceGroupCount)
            ResourceMoveBytes(ResourceTable[group], (ResourceTable[group] + delta),
                              ResourceTable[ResourceGroupCount] - ResourceTable[group]);
        for (; group <= ResourceGroupCount; group++)
            ResourceTable[group] += delta;
    }
    note_min_free();
    return 1;
}

/*
 * ResourceShift   [$515ea]
 * Inserts (delta > 0) or deletes (delta < 0) bytes at 'offset' of
 * resource 'id'.
 */
void ResourceShift(int16_t id, int32_t offset, int32_t delta)
{
    int32_t size;
    uint8_t *at;

    size = ResourceSize(id);
    if (offset < 0 || offset > size) {
        ShowError(FmtInvalidOffset, offset);
        return;
    }
    if (delta < 0) {
        if (offset - delta > size) {
            ShowError(FmtBadLength, delta);
            return;
        }
    } else if (!EnsureFarMemory(delta)) {
        return;
    }
    if (delta < 0) {
        at = ResourceAddr(id) + offset;
        ResourceMoveBytes((at - delta), at, size - offset + delta);
    }
    ResizeResourceGroup(id, delta);
    if (delta > 0) {
        at = ResourceAddr(id) + offset;
        ResourceMoveBytes(at, (at + delta), size - offset);
    }
}

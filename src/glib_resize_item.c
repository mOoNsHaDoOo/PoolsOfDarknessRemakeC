/* glib_resize_item.c - module m529c6 ($529C6-$52ABE) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"


extern __far char MsgResizeInvalidItem[];   /* $52AA2 */

/*
 * GlibResizeItem   [$529c6]
 * Changes the size of entry number index of the GLIB archive in group to
 * new_size: bytes are added or cut at the end of the entry and the
 * following offsets corrected.
 */
void GlibResizeItem(int16_t group, int16_t index, int32_t new_size)
{
    struct GlibHeader header;
    uint8_t *glib;
    int32_t *slot;
    int32_t delta, offset, change_at;
    int16_t i, count;

    glib = (uint8_t *)ResourceAddr(group);
    if (index < 0 || GlibCount(glib) <= index)
        ShowError((int32_t)MsgResizeInvalidItem, index);
    delta = new_size - GlibEntrySize(glib, index);
    if (delta == 0)
        return;
    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    count = header.count;
    header.file_size += delta;
    MoveMem((uint8_t *)&header, glib, sizeof(header));
    slot = ((struct GlibFile *)glib)->offsets;
    for (i = 0; i <= count; i++, slot++) {
        if (i <= index)
            continue;
        MoveMem((uint8_t *)slot, (uint8_t *)&offset, 4);
        if (i == index + 1) {
            /* the end of the entry: grow there, or cut the last bytes */
            change_at = offset;
            if (delta < 0)
                change_at += delta;
        }
        offset += delta;
        MoveMem((uint8_t *)&offset, (uint8_t *)slot, 4);
    }
    ResourceShift(group, change_at, delta);
}

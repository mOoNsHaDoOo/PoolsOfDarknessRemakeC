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
 * An invalid index only shows an error (ShowError returns unless the key
 * is q): the original goes on with a position it never set (sic; the
 * game never passes one).
 */
void GlibResizeItem(int16_t group, int16_t index, int32_t new_size)
{
    struct GlibHeader header;
    uint8_t *glib;
    int32_t *slot;
    int32_t delta, offset, change_at;
    int16_t i, count;

    glib = ResourceAddr(group);
    if (index < 0 || GlibCount(glib) <= index)
        ShowError(MsgResizeInvalidItem, index);
    delta = new_size - GlibEntrySize(glib, index);
    if (delta == 0)
        return;
    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    count = header.count;
    header.file_size += delta;
    GLIB_HEADER_SWAP(header);
    MoveMem(&header, glib, sizeof(header));
    slot = ((struct GlibFile *)glib)->offsets;
    for (i = 0; i <= count; i++, slot++) {
        if (i <= index)
            continue;
        MoveMem(slot, &offset, 4);
        BE_SWAP32(offset);
        if (i == index + 1) {
            /* the end of the entry: grow there, or cut the last bytes */
            change_at = offset;
            if (delta < 0)
                change_at += delta;
        }
        offset += delta;
        BE_SWAP32(offset);
        MoveMem(&offset, slot, 4);
    }
    ResourceShift(group, change_at, delta);
}

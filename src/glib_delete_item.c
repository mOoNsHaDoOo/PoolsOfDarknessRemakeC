/* glib_delete_item.c - module m528be ($528BE-$529C6) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"


extern __far char MsgDeleteInvalidItem[];   /* $529AA */

/*
 * GlibDeleteItem   [$528be]
 * Removes entry number index from the GLIB archive in group: its offset
 * leaves the table and its data is cut out; the offsets are corrected.
 */
void GlibDeleteItem(int16_t group, int16_t index)
{
    struct GlibHeader header;
    uint8_t *glib;
    int32_t *slot;
    int32_t size, offset, delete_at;
    int16_t i, count;

    glib = (uint8_t *)ResourceAddr(group);
    if (index < 0 || GlibCount(glib) <= index)
        ShowError((int32_t)MsgDeleteInvalidItem, index);
    size = GlibEntrySize(glib, index);
    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    count = header.count--;
    header.file_size -= size + 4;
    MoveMem((uint8_t *)&header, glib, sizeof(header));
    slot = ((struct GlibFile *)glib)->offsets;
    for (i = 0; i <= count; i++, slot++) {
        MoveMem((uint8_t *)slot, (uint8_t *)&offset, 4);
        offset -= 4;                        /* one slot less in the table */
        if (i == index)
            delete_at = offset;
        else if (i > index)
            offset -= size;
        MoveMem((uint8_t *)&offset, (uint8_t *)slot, 4);
    }
    ResourceShift(group, (int32_t)sizeof(struct GlibHeader) + (int32_t)index * sizeof(int32_t), -4L);
    ResourceShift(group, delete_at, -size);
}

/* glib_delete_item.c - module m528be ($528BE-$529C6) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"


extern __far char MsgDeleteInvalidItem[];   /* $529AA */

/*
 * GlibDeleteItem   [$528be]
 * Removes entry number index from the GLIB archive in group: its offset
 * leaves the table and its data is cut out; the offsets are corrected.
 * An invalid index only shows an error (ShowError returns unless the key
 * is q): the original goes on with a position it never set (sic).
 * Never called by the game (docs/UNUSED.md).
 */
void GlibDeleteItem(int16_t group, int16_t index)
{
    struct GlibHeader header;
    uint8_t *glib;
    int32_t *slot;
    int32_t size, offset, delete_at;
    int16_t i, count;

    glib = ResourceAddr(group);
    if (index < 0 || GlibCount(glib) <= index)
        ShowError(MsgDeleteInvalidItem, index);
    size = GlibEntrySize(glib, index);
    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    count = header.count--;
    header.file_size -= size + sizeof(offset);
    GLIB_HEADER_SWAP(header);
    MoveMem(&header, glib, sizeof(header));
    slot = ((struct GlibFile *)glib)->offsets;
    for (i = 0; i <= count; i++, slot++) {
        MoveMem(slot, &offset, sizeof(offset));
        BE_SWAP32(offset);
        offset -= sizeof(offset);                        /* one slot less in the table */
        if (i == index)
            delete_at = offset;
        else if (i > index)
            offset -= size;
        BE_SWAP32(offset);
        MoveMem(&offset, slot, sizeof(offset));
        BE_SWAP32(offset);
    }
    ResourceShift(group, (int32_t)sizeof(struct GlibHeader) + (int32_t)index * sizeof(int32_t),
                  -4L);
    ResourceShift(group, delete_at, -size);
}

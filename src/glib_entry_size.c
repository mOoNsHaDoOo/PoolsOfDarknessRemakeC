/* glib_entry_size.c - module m51c3a ($51C3A-$51CF6) of the original program.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgLBISizeBadLib[];   /* $51CC2 */
extern __far char MsgSizeInvalidItem[]; /* $51CE0 */

/*
 * GlibEntrySize   [$51c3a]
 * Size of entry number entry of a GLIB archive: the difference between
 * its offset and the next one (0 and an error if not valid).
 */
int32_t GlibEntrySize(void *glib, int16_t entry)
{
    struct GlibHeader header;
    int32_t offsets[2];        /* this entry, the next one */

    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    if (header.magic != GLIB_MAGIC) {
        ShowError((int32_t)MsgLBISizeBadLib);
        return 0;
    }
    if (entry < 0 || entry >= header.count) {
        ShowError((int32_t)MsgSizeInvalidItem, entry, header.count);
        return 0;
    }
    MoveMem((uint8_t *)&((struct GlibFile *)glib)->offsets[entry], (uint8_t *)offsets, 8);
    return offsets[1] - offsets[0];
}

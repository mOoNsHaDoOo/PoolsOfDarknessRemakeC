/* glib_entry_addr.c - module m51b80 ($51B80-$51C3A) of the original program.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgLBIBaseBadLib[];   /* $51C06 */
extern __far char MsgAddrInvalidItem[]; /* $51C24 */

/*
 * GlibEntryAddr   [$51b80]
 * Address of entry number entry of a GLIB archive (0 and an error if the
 * archive or the number is not valid).  The header and the offset are
 * copied out byte by byte: the archive need not be aligned.
 */
uint8_t *GlibEntryAddr(void *glib, int16_t entry)
{
    struct GlibHeader header;
    int32_t offset;

    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    if (header.magic != GLIB_MAGIC) {
        ShowError((int32_t)MsgLBIBaseBadLib);
        return NULL;
    }
    if (entry < 0 || entry >= header.count) {
        ShowError((int32_t)MsgAddrInvalidItem, entry, header.count);
        return NULL;
    }
    MoveMem((uint8_t *)&((struct GlibFile *)glib)->offsets[entry], (uint8_t *)&offset, 4);
    return (uint8_t *)glib + offset;
}

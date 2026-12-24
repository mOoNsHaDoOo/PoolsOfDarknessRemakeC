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

    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    if (header.magic != GLIB_MAGIC) {
        ShowError(MsgLBIBaseBadLib);
        return NULL;
    }
    if (entry < 0 || entry >= header.count) {
        ShowError(MsgAddrInvalidItem, entry, header.count);
        return NULL;
    }
    MoveMem(&((struct GlibFile *)glib)->offsets[entry], &offset, 4);
    BE_SWAP32(offset);
    return (uint8_t *)glib + offset;
}

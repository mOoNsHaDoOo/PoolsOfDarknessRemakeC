/* glib_count.c - module m51ad4 ($51AD4-$51B2A) of the original program.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgLBCountBadLib[];   /* $51B0C */

/*
 * GlibCount   [$51ad4]
 * Number of entries of a GLIB archive (0 and an error if it is not one).
 */
int16_t GlibCount(void *glib)
{
    struct GlibHeader header;

    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    if (header.magic != GLIB_MAGIC) {
        ShowError(MsgLBCountBadLib);
        return 0;
    }
    return header.count;
}

#ifdef POD_HOST
/*
 * GlibHeaderSwap   (host build)
 * The numbers of a header copied out of an archive change byte order.
 */
void GlibHeaderSwap(struct GlibHeader *header)
{
    BE_SWAP32(header->magic);
    BE_SWAP32(header->file_size);
    BE_SWAP16(header->count);
    BE_SWAP32(header->type);
}
#endif

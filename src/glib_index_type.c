/* glib_index_type.c - module m51cf6 ($51CF6-$51D52) of the original program.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgLBIndxTypeBadLib[];    /* $51D30 */

/*
 * GlibIndexType   [$51cf6]
 * The index type byte of a GLIB archive header (0 and an error if it is
 * not one).  Nothing calls it.  The original extends the byte to a word
 * only; the high word of the result is what MoveMem left in D0, zero here.
 */
int32_t GlibIndexType(void *glib)
{
    struct GlibHeader header;

    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    if (header.magic != GLIB_MAGIC) {
        ShowError(MsgLBIndxTypeBadLib);
        return 0;
    }
    return (uint16_t)(int16_t)header.index_type;
}

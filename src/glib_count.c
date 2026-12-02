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

    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    if (header.magic != GLIB_MAGIC) {
        ShowError((int32_t)MsgLBCountBadLib);
        return 0;
    }
    return header.count;
}

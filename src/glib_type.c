/* glib_type.c - module m51b2a ($51B2A-$51B80) of the original program.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgLBTypeBadLib[];    /* $51B62 */

/*
 * GlibType   [$51b2a]
 * The type long of a GLIB archive header (0 and an error if it is not one).
 * Never called by the game (docs/UNUSED.md).
 */
int32_t GlibType(void *glib)
{
    struct GlibHeader header;

    MoveMem(glib, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    if (header.magic != GLIB_MAGIC) {
        ShowError(MsgLBTypeBadLib);
        return 0;
    }
    return header.type;
}

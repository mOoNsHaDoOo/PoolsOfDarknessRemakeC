/* create_empty_picture.c - module m2c384 ($2C384-$2C418) of the original
 * program.
 *
 * A picture slot holding an empty glib with a number of empty items, to
 * be filled at run time (the combat icons drawn by the game).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char MsgActivePicture[];    /* $2C412 name of the glib */

/*
 * CreateEmptyPicture   [$2c384]
 * Takes a free picture slot for *handle (freeing the old picture) and
 * makes in it an empty glib of items empty items.
 */
void CreateEmptyPicture(struct PictureSlot **handle, int16_t items)
{
    int16_t slot;
    uint16_t left = items;

    if (*handle != NULL)
        FreePicture(handle);
    for (slot = 0; slot < 16 && PictureSlots[slot].resource >= 0; slot++)
        ;
    *handle = &PictureSlots[slot];
    slot += FIRST_GROUP;
    (*handle)->resource = slot;
    (*handle)->entry = -1;
    CreateEmptyGlib(MsgActivePicture, slot, TILE_MAGIC);
    while (left-- > 0)
        GlibInsertItem(slot, 0, 0);
}

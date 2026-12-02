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

extern struct PictureSlot PictureSlots[16];  /* $74D88 */

extern __far char MsgActivePicture[];    /* $2C412 name of the glib */

#define GLIB_TYPE           0x54494c45  /* 'TILE' */
#define FIRST_GROUP         2           /* resource group of PictureSlots[0] */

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
    CreateEmptyGlib((int32_t)MsgActivePicture, slot, GLIB_TYPE);
    while (left-- > 0)
        GlibInsertItem(slot, 0, 0);
}

/* translate_colours.c - module m50a0e ($50A0E-$50B16) of the original
 * program.
 *
 * Changes the colours of an image through a colour map (the colours of
 * the combat icons).
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

#define MAP_SIZE         0x20

extern __far char FmtInvalidClrTran[];  /* $50AF8 */

/*
 * CopyColourMap   [$50a0e]
 * Copies the 32 entries of the map, on screens with 8 pixels per byte
 * only.
 */
void CopyColourMap(uint8_t *map, uint8_t *copy)
{
    if (PixelByteShift() == 3)
        MoveMem(map, copy, MAP_SIZE);
}

/*
 * TranslateImageColours   [$50a30]
 * Every pixel of entry 'entry' of a library takes the colour 'map' gives
 * for its colour (the mask of a masked image is left alone).  The copy of
 * the map is not filled on other screens (sic: then it is stack garbage).
 */
void TranslateImageColours(uint8_t *glib, int16_t entry, uint8_t *map)
{
    struct ImageInfo info;
    uint8_t map_copy[256];
    uint8_t *data;
    int16_t plane_size;

    data = (uint8_t *)ImageHeader(glib, entry, &info);
    if (data == NULL)
        return;
    CopyColourMap(map, map_copy);
    plane_size = info.width * info.height;
    if ((info.format & 0x0f) == IMG_MASKED)
        data += plane_size;
    else if ((info.format & 0x0f) != IMG_PLANES && (info.format & 0x0f) != IMG_TRANSPARENT)
        ShowError((int32_t)FmtInvalidClrTran, (int16_t)info.format);
    if (PlaneCount() == 5 && (info.format & 0xf0) == 0xe0)
        TranslatePlanes5(data, plane_size, plane_size, map_copy);
    else
        TranslatePlanes4(data, plane_size, plane_size, map_copy);
}

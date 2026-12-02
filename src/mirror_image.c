/* mirror_image.c - module m5093a ($5093A-$50A0E) of the original program.
 *
 * Mirrors an image left to right (the combat icons face the other way).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char FmtInvalidMirror[];   /* $509F2 */

/*
 * MirrorImage   [$5093a]
 * Reverses every row of every plane (and of the mask) of entry 'entry'
 * of a library; only plain, masked and transparent images can be
 * mirrored (the others are mirrored anyway after the error).
 */
void MirrorImage(uint8_t *glib, int16_t entry)
{
    struct ImageInfo info;
    uint8_t *data;
    int16_t width, planes, rows;

    data = (uint8_t *)ImageHeader(glib, entry, &info);
    if (data == NULL)
        return;
    width = info.width;
    if ((info.format & 0xf0) == 0)
        planes = 4;
    else if ((info.format & 0xf0) == 0xe0)
        planes = 5;
    else
        planes = 1;
    if ((info.format & 0x0f) == IMG_MASKED)
        planes++;
    else if ((info.format & 0x0f) != IMG_PLANES && (info.format & 0x0f) != IMG_TRANSPARENT)
        ShowError((int32_t)FmtInvalidMirror, (int16_t)info.format);
    while (--planes >= 0) {
        for (rows = info.height; --rows >= 0; ) {
            ReverseBytes(data, width);
            data += width;
        }
    }
}

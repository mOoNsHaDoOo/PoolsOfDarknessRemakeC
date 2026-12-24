/* load_image_palette.c - module m50b16 ($50B16-$50C20) of the original
 * program.
 *
 * Reads a palette image of a library: the colours and the colour cycling
 * ranges.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

/* the ImageInfo of an IMG_PALETTE image */
struct PaletteInfo {
    uint8_t unused;       /* never read */
    uint8_t flags;        /* PAL_* */
    int16_t  first;        /* first colour (PAL_RANGE) */
    int16_t  count;        /* colours (PAL_RANGE) */
    uint8_t cycles;       /* colour cycling ranges after the colours, 4 bytes each
                           * (PAL_CYCLES) */
    uint8_t format;       /* ImageInfo.format: IMG_PALETTE */
};
#define PAL_RANGE        0x01
#define PAL_CYCLES       0x02

extern __far char FmtInvalidPalette2[]; /* $50C04 */

/*
 * LoadImagePalette   [$50b16]
 * Copies the colours (all those of the screen unless a range is given)
 * and the cycling ranges of entry 'entry' of resource 'res' and passes
 * them on; the routine they are passed to ($53F10) does nothing.
 * Never called by the game (docs/UNUSED.md).
 */
void LoadImagePalette(int16_t res, int16_t entry)
{
    struct PaletteInfo info;
    uint8_t rgb[0x300];
    uint8_t cycles[0x40];
    uint8_t *data;
    int16_t first, count;

    data = ImageHeader(ResourceAddr(res), entry, (struct ImageInfo *)&info);
    if (data == NULL)
        return;
#ifdef POD_HOST
    /* ImageHeader turned the first two bytes around as the word height of
     * an ImageInfo: the flags are in the first one now */
    info.flags = info.unused;
#endif
    if ((info.format & 0x0f) != IMG_PALETTE) {
        ShowError(FmtInvalidPalette2, res, entry);
        return;
    }
    if (info.flags & PAL_RANGE) {
        first = info.first;
        count = info.count;
    } else {
        first = 0;
        if (Is256ColourDisplay())
            count = 0x100;
        else
            count = (PixelByteShift() != 0) ? 0x10 : 0x100;
    }
    if (!(info.flags & PAL_CYCLES))
        info.cycles = 0;
    MoveMem(data, rgb, count * 3);
    data += (int16_t)(count * 3);
    MoveMem(data, cycles, info.cycles << 2);
    /* the original passes (first, count, rgb, info.cycles, cycles) */
    PaletteHookNop();
    (void)first;        /* computed for that call only */
}

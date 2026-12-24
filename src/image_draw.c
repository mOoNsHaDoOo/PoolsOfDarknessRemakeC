/* image_draw.c - module m4fe22 ($4FE22-$5093A) of the original program.
 *
 * Images of the picture and tile libraries (GLIB entries, see
 * docs/RESOURCES.md): an 8-byte ImageInfo, then the data in one of the
 * formats IMG_*.  Drawing at a position in virtual coordinates, clipped to
 * the clip rectangle, plane by plane; the mouse pointer made from an
 * image; the palettes kept in the libraries; the inversion of the tile
 * masks when a tile library is loaded.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"

#define PLANES(format)   (((format) & 0xf0) == 0 ? 4 : ((format) & 0xf0) == 0xe0 ? 5 : 1)
#define KIND(format)     ((format) & 0x0f)
#define LINE_BYTES       200    /* DrawRLEImage: one unpacked row */
#define CHUNKY_STRIDE    40     /* ChunkyToPlanar4: bytes per plane row */

/* an image of a composite (IMG_COMPOSITE) */
struct ImagePart {
    uint8_t entry;        /* image of the same library */
    uint8_t count;        /* number of parts (read again from every part) */
    int16_t  dy, dx;      /* pixels from the position of the composite */
};

/* (the clip rectangle, ClipTop ... ClipRight in pixels, is in pod_vars.h) */
extern int16_t TileGroupRows;                  /* $752AA rows of the plain bottom part of
                                                  IMG_TILE_SPLIT */

/* the mouse pointer made from an image */
extern struct PointerPicture CustomPointerImage;  /* $750A2 */

extern __far char FmtInvalidPalette[];  /* $5091E */

/*
 * TextHuffmanTable   [$4fe22]
 * The work buffer DBBuffer: it holds the decode tables of the texts
 * (MakeHuffmanTable, HuffmanDecode) or the LZW dictionary of an entry
 * being unpacked (struct LzwTable, GlibUnpackEntry).
 */
void *TextHuffmanTable(void)
{
    return DBBuffer;
}

/*
 * ImageHeader   [$4fe28]
 * Copies the ImageInfo of entry 'entry' of a library (entry < 0: 'glib'
 * is the image itself) and returns the address of its data.
 */
uint8_t *ImageHeader(uint8_t *glib, int16_t entry, struct ImageInfo *info)
{
    uint8_t *image;

    if (entry >= 0)
        image = GlibEntryAddr(glib, entry);
    else
        image = glib;
    MoveMem(image, info, sizeof(struct ImageInfo));
    BE_SWAP16(info->height);
    BE_SWAP16(info->y_origin);
    BE_SWAP16(info->x_origin);
    return image + sizeof(struct ImageInfo);
}

/*
 * ReadImageSize   [$4fe64]
 * The two words before IMG_RLE_CLIPPED data; returns the data after them.
 */
uint8_t *ReadImageSize(uint8_t *data, uint16_t *packed_size, uint16_t *plane_size)
{
    uint16_t sizes[2];

    MoveMem(data, sizes, sizeof(sizes));
    *packed_size = BE16U(sizes[0]);
    *plane_size = BE16U(sizes[1]);
    return data + 4;
}

/*
 * InvertTileMaskCb   [$4fe9e]
 * Load callback of the tile libraries ('TILE' signature): inverts the mask
 * of the entry, whose size stays the same.
 */
int32_t InvertTileMaskCb(int16_t group, int32_t offset, int32_t size)
{
    InvertImageMask(group, offset);
    return size;
}

/*
 * InvertBytes   [$4feb0]
 * Inverts 'count' bytes ('end' is not used).
 */
void InvertBytes(uint8_t *end, uint8_t *data, int16_t count)
{
    while (--count >= 0) {
        *data ^= 0xff;
        data++;
    }
}

/*
 * InvertImageMask   [$4fed6]
 * Inverts the mask of an image at 'offset' in resource 'group': the first
 * plane of IMG_MASKED, the masked rows of IMG_TILE_SPLIT.
 */
void InvertImageMask(int16_t group, int32_t offset)
{
    struct ImageInfo info;
    uint8_t *data, *mask;
    int16_t size;

    data = ImageHeader(ResourceAddr(group) + offset, -1, &info);
    if (data == NULL)
        return;
    switch (KIND(info.format)) {
    case IMG_MASKED:
        mask = data;
        data += (int16_t)(info.width * info.height);
        InvertBytes(data, mask, info.width * info.height);
        break;
    case IMG_TILE_SPLIT:
        mask = data;
        size = (info.height - TileGroupRows) * info.width;
        data += size;
        InvertBytes(data, mask, size);
        break;
    }
}

/*
 * DrawImageBits   [$4ff78]
 * Draws 'planes' planes of an image (plane_size bytes apart) at pixel
 * (y, x): IMG_PLANES copies them, IMG_MASKED draws them through the mask
 * plane in front of them.  The blitter is used when everything is word
 * aligned.  'skip' bytes are left out at the end of each row.
 */
void DrawImageBits(uint8_t *data, int16_t y, int16_t x, int16_t plane_size, int16_t rows,
                   int16_t width, int16_t planes, int16_t skip, int16_t mode)
{
    uint8_t *mask;
    int16_t p;

    switch ((uint8_t)mode) {
    case IMG_PLANES:
        SetDrawPos(y, x);
        if (!(width & 1) && !(skip & 1) && !((x >> PixelByteShift()) & 1)) {
            for (p = 0; p < planes; p++) {
                SelectPlane(p);
                BlitCopy(data, rows, width, skip);
                data += plane_size;
            }
        } else {
            for (p = 0; p < planes; p++) {
                SelectPlane(p);
                PutScreenBlock(data, rows, width, skip);
                data += plane_size;
            }
        }
        break;
    case IMG_MASKED:
        SetDrawPos(y, x);
        if (!(width & 1) && !(skip & 1) && !((x >> PixelByteShift()) & 1)) {
            mask = data;
            for (p = 0; p < planes; p++) {
                data += plane_size;
                SelectPlane(p);
                BlitMasked(data, mask, rows, width, skip);
            }
        } else if (planes >= 4) {
            DrawPackedImage(data, plane_size, rows, width, skip, planes);
        } else {
            mask = data;
            for (p = 0; p < planes; p++) {
                data += plane_size;
                SelectPlane(p);
                PutMaskedBlock(data, mask, rows, width, skip);
            }
        }
        break;
    }
}

/*
 * DrawPackedPlanesImage   [$500c2]
 * IMG_TYPE7 images, packed plane by plane: for each plane the original
 * calls an unpacking routine (BlitHookNop $54178, empty here) with
 * (skip_top, skip_bottom, rows, skip_left, visible width, data) and takes
 * what it returns in D0 as the start of the next plane's data, as
 * UnpackRleClipped does for IMG_RLE_CLIPPED; nothing is drawn.
 */
void DrawPackedPlanesImage(int16_t y, int16_t x, int16_t rows, int16_t width, int16_t planes,
                           int16_t skip_top, int16_t skip_left, int16_t skip_bottom,
                           int16_t skip_right, uint8_t *data)
{
    int16_t p;

    SetDrawPos(y, x);
    for (p = 0; p < planes; p++) {
        SelectPlane(p);
        BlitHookNop();
        data = (uint8_t *)__builtin_getreg(REG_D0);  /* whatever is left in D0 */
        (void)data;     /* (stored as the original does; never read) */
    }
}

/*
 * DrawRLEImage   [$5011a]
 * IMG_RLE: each row is PackBits data of all the planes (unpacked into a
 * line buffer); 4-plane images keep 4-bit pixels, converted to planes.
 * The rows above the clip rectangle are unpacked and dropped.
 */
void DrawRLEImage(int16_t y, int16_t x, int16_t rows, int16_t width, int16_t planes,
                  int16_t skip_top, int16_t skip_left, int16_t skip_right, uint8_t *data)
{
    uint8_t line[LINE_BYTES];
    uint8_t chunky_planes[8][CHUNKY_STRIDE];
    int16_t line_size, visible, p;

    line_size = width * planes;
    if (PlaneCount() != planes && planes != 4)
        line_size <<= 2;
    visible = width - skip_left - skip_right;
    while (--skip_top >= 0)
        data = UnpackBits(data, line, line_size);
    if (planes == 4) {
        while (--rows >= 0) {
            data = UnpackBits(data, line, line_size);
            SetDrawPos(y++, x);
            ChunkyToPlanar4(line, chunky_planes[0], CHUNKY_STRIDE, line_size);
            for (p = 0; p < planes; p++) {
                SelectPlane(p);
                PutScreenBlock(&chunky_planes[p][skip_left], 1, visible, 0);
            }
        }
    } else {
        while (--rows >= 0) {
            data = UnpackBits(data, line, line_size);
            SetDrawPos(y++, x);
            if (planes < 4)
                planes = 4;     /* sic: 4 planes are drawn from the line */
            for (p = 0; p < planes; p++) {
                SelectPlane(p);
                PutScreenBlock(&line[(int16_t)(width * p) + skip_left], 1, visible, 0);
            }
        }
    }
}

/*
 * DrawImageClipped   [$5024e]
 * Draws image data at pixel (y, x), clipped: the parts outside the clip
 * rectangle are skipped (rows above and below, bytes left and right).
 */
void DrawImageClipped(uint8_t *data, int16_t height, int16_t width, int16_t y, int16_t x,
                      int16_t format)
{
    int16_t planes, plane_size, part_format, top_rows, p;
    int16_t skip_top, skip_bottom, skip_left, skip_right;
    uint16_t packed_size;
    uint8_t *packed;

    if (y >= ClipBottom || y + height <= ClipTop || x >= ClipRight
        || (width << PixelByteShift()) + x <= ClipLeft)
        return;
    planes = PLANES((uint8_t)format);
    format = KIND((uint8_t)format);

    if ((uint8_t)format == IMG_TILE_SPLIT) {
        /* masked rows over the tile group, plain rows in it */
        top_rows = TileGroupRows;
        part_format = plane_size = 0;   /* 5 planes: left unset in the original */
        switch (planes) {
        case 1:
            plane_size = (width * 2) * (height - top_rows);
            part_format = 0x80;
            break;
        case 4:
            part_format = 0;
            plane_size = (int16_t)((int32_t)(int16_t)((height - top_rows) * width) * 5);
            break;
        }
        if (height > top_rows)
            DrawImageClipped(data, height - top_rows, width, y, x, part_format + 1);
        DrawImageClipped(data + (uint16_t)plane_size, top_rows, width, y + height - top_rows, x,
                         part_format);
        return;
    }

    plane_size = height * width;
    skip_top = (y < ClipTop) ? ClipTop - y : 0;
    if (y + height > ClipBottom) {
        skip_bottom = height - (ClipBottom - y);
        height = ClipBottom - y;
    } else {
        skip_bottom = 0;
    }
    skip_left = (x < ClipLeft) ? (int16_t)(ClipLeft - x) >> PixelByteShift() : 0;
    if ((width << PixelByteShift()) + x > ClipRight) {
        skip_right = (width << PixelByteShift()) + x - ClipRight;
        skip_right >>= PixelByteShift();
    } else {
        skip_right = 0;
    }
    y += skip_top;
    x = MaxWord(x, ClipLeft);
    height -= skip_top;

    if ((uint8_t)format == IMG_RLE_CLIPPED) {
        /* plane_size is signed in the other formats; here it is the
         * unsigned word ReadImageSize reads */
        packed = ReadImageSize(data, &packed_size, (uint16_t *)&plane_size);
        data = packed + packed_size;
        for (p = 0; p < planes; p++) {
            SelectPlane(p);
            SetDrawPos(y, x);
            UnpackRleClipped(skip_top, height, skip_left, width - skip_left - skip_right,
                             packed, data);
            data += (uint16_t)plane_size;
        }
    } else if ((uint8_t)format == IMG_RLE) {
        DrawRLEImage(y, x, height, width, planes, skip_top, skip_left, skip_right, data);
    } else if ((uint8_t)format == IMG_TYPE7) {
        DrawPackedPlanesImage(y, x, height, width, planes, skip_top, skip_left, skip_bottom,
                       skip_right, data);
    } else {
        data += (int16_t)(skip_top * width + skip_left);
        skip_right += skip_left;
        width -= skip_right;
        if (height > 0 && width > 0)
            DrawImageBits(data, y, x, plane_size, height, width, planes, skip_right,
                          (uint8_t)format);
    }
}

/*
 * DrawPicture   [$5050c]
 * Draws entry 'entry' of a library at (y, x) in virtual coordinates
 * (minus the origin of the image); a composite draws its parts.
 */
void DrawPicture(int16_t y, int16_t x, uint8_t *glib, int16_t entry)
{
    struct ImageInfo info;
    struct ImagePart part;
    uint8_t *data;
    int16_t count, i;

    VirtualToPixel(y, x, &y, &x);
    data = ImageHeader(glib, entry, &info);
    if (data == NULL)
        return;
    y -= info.y_origin;
    x -= info.x_origin;
    if (KIND(info.format) == IMG_COMPOSITE) {
        count = 1;
        for (i = 0; i < count; i++) {
            MoveMem(data, &part, sizeof(part));
            data += sizeof(part);
            BE_SWAP16(part.dy);
            BE_SWAP16(part.dx);
            DrawPicture(y + part.dy, x + part.dx, glib, part.entry);
            count = part.count;
        }
    } else {
        DrawImageClipped(data, info.height, info.width, y, x, info.format);
    }
}

/*
 * DrawResourcePicture   [$505e6]
 * DrawPicture of an image of resource 'res'.
 */
void DrawResourcePicture(int16_t y, int16_t x, int16_t res, int16_t entry)
{
    DrawPicture(y, x, ResourceAddr(res), entry);
}

/*
 * DrawPictureById   [$50608]
 * The same as DrawResourcePicture.
 * Never called by the game (docs/UNUSED.md).
 */
void DrawPictureById(int16_t y, int16_t x, int16_t res, int16_t entry)
{
    DrawPicture(y, x, ResourceAddr(res), entry);
}

/*
 * SetTileGroup   [$5062a]
 * Number of rows of the plain bottom part of the IMG_TILE_SPLIT images
 * (the rows above it are the masked part).
 */
void SetTileGroup(int16_t rows)
{
    TileGroupRows = rows;
}

/*
 * ImageScreenRect   [$50632]
 * The rectangle (pixels, clipped) an image would cover drawn at (y, x);
 * all 0 when nothing would be visible.
 */
void ImageScreenRect(int16_t y, int16_t x, int16_t res, int16_t entry, int16_t *top, int16_t *left,
                     int16_t *bottom, int16_t *right)
{
    struct ImageInfo info;
    int16_t y_end, x_end;

    if (ImageHeader(ResourceAddr(res), entry, &info) == NULL)
        return;
    VirtualToPixel(y, x, &y, &x);
    x -= info.x_origin;
    y -= info.y_origin;
    y_end = y + info.height;
    x_end = (info.width << PixelByteShift()) + x;
    *top = MaxWord(y, ClipTop);
    *left = MaxWord(x, ClipLeft);
    *bottom = MinWord(y_end, ClipBottom);
    *right = MinWord(x_end, ClipRight);
    if (*top >= *bottom || *left >= *right) {
        *right = 0;
        *left = 0;
        *bottom = 0;
        *top = 0;
    }
}

/*
 * SetPointerFromImage   [$5070c]
 * Makes the mouse pointer from an image (IMG_MASKED: the mask, then the
 * planes), cut to the size the hardware sprite allows.
 */
void SetPointerFromImage(int16_t res, int16_t entry)
{
    struct ImageInfo info;
    uint8_t *data;
    int16_t plane_size, copy_size, p;

    data = ImageHeader(ResourceAddr(res), entry, &info);
    if (data == NULL)
        return;
    plane_size = info.width * info.height;
    copy_size = plane_size;
    info.width <<= PixelByteShift();
    if ((int16_t)(PlaneCount() * plane_size) > (int16_t)sizeof(CustomPointerImage.image)) {
        info.height = MinWord(info.height, PlaneCount() > 1 ? 16 : 24);
        info.width = (uint8_t)MinWord(info.width, ScreenWidth() > 400 ? 32 : 16);
        copy_size = (int16_t)sizeof(CustomPointerImage.image) / PlaneCount();
    }
    SetMem(&CustomPointerImage, sizeof(CustomPointerImage), 0);
    CustomPointerImage.hot_y = (int8_t)info.y_origin;
    CustomPointerImage.hot_x = (int8_t)info.x_origin;
    CustomPointerImage.height = (uint8_t)info.height;
    CustomPointerImage.width = info.width;
    MoveMem(data, CustomPointerImage.image, (Is256ColourDisplay() ? PlaneCount() : 1) * copy_size);
    data += (int32_t)(Is256ColourDisplay() ? PlaneCount() : 1) * plane_size;
    for (p = 0; p < MinWord(PlaneCount(), 4); p++) {
        if (p == 0 || !(info.format & 0xe0) || (info.format & 0xf0) >= 0xd0)
            MoveMem(data, CustomPointerImage.planes[p], copy_size);
        else
            SetMem(CustomPointerImage.planes[p], copy_size, 0);
        data += plane_size;
    }
    SetPointerImage(&CustomPointerImage);
}

/*
 * LoadResourcePalette   [$50890]
 * Sets the palette of entry 'entry' of resource 'res' (an IMG_PALETTE
 * image); with 'swap' through SetPaletteSwap (the original also passes it
 * the fourth argument, which it does not read).
 */
void LoadResourcePalette(int16_t res, int16_t entry, int16_t swap, ...)
{
    struct ImageInfo info;
    uint8_t palette[0x300];
    uint8_t *data;

    data = ImageHeader(ResourceAddr(res), entry, &info);
    if (data == NULL)
        return;
    if (KIND(info.format) != IMG_PALETTE) {
        ShowError(FmtInvalidPalette, res, entry);
        return;
    }
    MoveMem(data, palette, sizeof(palette));
    if ((int8_t)swap)
        SetPaletteSwap(palette);
    else
        SetPalette(palette);
}

/* image_draw.h - module m4fe22 ($4FE22-$5093A): drawing the images of the
 * picture libraries (clipped, in the formats of the game), the mouse
 * pointer and the palettes of the libraries.
 * Hand-written interface of src/image_draw.c. */
#ifndef POD_IMAGE_DRAW_H
#define POD_IMAGE_DRAW_H

/* the 8 bytes before the data of an image (ImageHeader) */
struct ImageInfo {
    int16_t  height;       /* +0 rows */
    int16_t  y_origin;     /* +2 subtracted from the position (pointer: hot spot) */
    int16_t  x_origin;     /* +4 */
    uint8_t width;        /* +6 bytes per row of a plane */
    uint8_t format;       /* +7 low nibble: IMG_*; high nibble: planes (0: 4, $E0: 5, other: 1) */
};

/* the custom mouse pointer (CustomPointerImage, DATA $750A2, $204 bytes) */
struct PointerImage {
    uint8_t hot_y, hot_x;       /* hot spot */
    uint8_t height, width;      /* rows, pixels */
    uint8_t image[0x100];       /* mask/image planes */
    uint8_t planes[4][0x40];    /* colour planes */
};

/* ImageInfo.format, low nibble */
#define IMG_PLANES       0      /* plain bitplanes */
#define IMG_MASKED       1      /* a mask plane, then the bitplanes */
#define IMG_RLE          2      /* PackBits rows */
#define IMG_RLE_CLIPPED  3      /* packed planes (UnpackRleClipped) */
#define IMG_TRANSPARENT  5      /* (Mirror/ClrTran accept it) */
#define IMG_TYPE7        7      /* drawn by an empty routine */
#define IMG_PALETTE      8      /* $300 bytes of RGB */
#define IMG_COMPOSITE    9      /* a list of other images of the library */
#define IMG_TILE_SPLIT   10     /* masked top part, plain bottom (SetTileGroup rows) */

uint8_t *TextHuffmanTable(void);
uint8_t *ImageHeader(uint8_t *glib, int16_t entry, struct ImageInfo *info);  /* returns the data */
uint8_t *ReadImageSize(uint8_t *data, uint16_t *packed_size, uint16_t *plane_size);
int32_t InvertTileMaskCb(int16_t id, int32_t offset, int32_t result);
void InvertBytes(uint8_t *end, uint8_t *data, int16_t count);
void InvertImageMask(int16_t id, int32_t offset);
void DrawImageBits(uint8_t *data, int16_t y, int16_t x, int16_t plane_size, int16_t rows, int16_t width,
                   int16_t planes, int16_t skip, int16_t mode);
void DrawImageType7(int16_t y, int16_t x, int16_t rows, int16_t width, int16_t planes, int16_t skip_top,
                    int16_t skip_left, int16_t skip_bottom, int16_t skip_right, uint8_t *data);
void DrawRLEImage(int16_t y, int16_t x, int16_t rows, int16_t width, int16_t planes, int16_t skip_top,
                  int16_t skip_left, int16_t skip_right, uint8_t *data);
void DrawImageClipped(uint8_t *data, int16_t height, int16_t width, int16_t y, int16_t x, int16_t format);
void DrawPicture(int16_t y, int16_t x, uint8_t *glib, int16_t entry);
void DrawResourcePicture(int16_t y, int16_t x, int16_t res, int16_t entry);
void DrawPictureById(int16_t y, int16_t x, int16_t res, int16_t entry);
void SetTileGroup(int16_t rows);
void ImageScreenRect(int16_t y, int16_t x, int16_t res, int16_t entry, int16_t *top, int16_t *left,
                     int16_t *bottom, int16_t *right);
void SetPointerFromImage(int16_t res, int16_t entry);
void LoadResourcePalette(int16_t res, int16_t entry, int16_t swap, ...);   /* swap: then a int16_t for SetPaletteSwap */

#endif

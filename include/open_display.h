/* open_display.h - module m52d34 ($52D34-$52F3E): opening the double
 * buffered display.  Hand-written interface of src/open_display.c, and
 * the parts of the Intuition and graphics structures the display code
 * uses (layouts of the 1.3 includes). */
#ifndef POD_OPEN_DISPLAY_H
#define POD_OPEN_DISPLAY_H

#define SCREEN_PLANES_MAX   5
#define COLOUR_COUNT        (Colours32 ? 32L : 16L)    /* colours of the palette (LoadRGB4) */

/* struct ViewPort ($28 bytes) */
struct ViewPortData {
    uint8_t data[0x28];
};

/* struct RastPort ($64 bytes) */
struct RastPortData {
    uint8_t layer_to_gels[0x18];
    uint8_t mask;                   /* +$18 planes written */
    uint8_t pens_and_more[0x64 - 0x19];
};

/* struct BitMap */
struct BitMapData {
    uint16_t bytes_per_row;
    uint16_t rows;
    uint8_t  flags;
    uint8_t  depth;
    uint16_t pad;
    uint8_t *planes[8];
};

/* struct Screen (up to its bitmap) */
struct DisplayScreen {
    uint8_t  head[0x2c];            /* next screen, windows, size, title ... */
    struct ViewPortData viewport;   /* +$2C */
    struct RastPortData rastport;   /* +$54 */
    struct BitMapData bitmap;       /* +$B8 */
};

/* struct NewScreen ($20 bytes) */
struct NewScreenDef {
    int16_t  left, top, width, height;
    int16_t  depth;                 /* +$08 */
    uint8_t  rest[0x20 - 10];
};

/* struct NewWindow ($30 bytes) */
struct NewWindowDef {
    uint8_t  head[0x1e];
    struct DisplayScreen *screen;   /* +$1E the custom screen */
    uint8_t  rest[0x30 - 0x22];
};

/* each game screen and its window ($738EC, $7393C) */
struct ScreenSetup {
    struct NewScreenDef new_screen;
    struct NewWindowDef new_window;
};

void SetColourMode(int16_t mode);
void OpenDisplay(void);

#endif

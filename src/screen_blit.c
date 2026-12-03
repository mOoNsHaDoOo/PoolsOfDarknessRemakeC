/* screen_blit.c - module m52f3e ($52F3E-$54416) of the original program.
 *
 * The double buffered display: two screens of 320x200, 4 bitplanes (5 in
 * 32 colour mode), 40 bytes a row.  DrawBufferIndex is the screen the game
 * draws into, VisibleScreen the one in front; with DrawHiddenFlag set the
 * drawing goes to the hidden screen, otherwise to the visible one.
 * Here: closing and reopening the display, swapping and copying screens,
 * the 8x8 font, rectangles and scrolling (through the graphics library),
 * the palette, the drawing position used by the blitter routines
 * (DrawAddress, in plane CurrentPlane), copying blocks of a plane, the
 * clipped run-length images and the timer.
 *
 * Coordinates are (row, column): rows are pixel lines, columns pixels;
 * the virtual coordinates of the callers go through VirtualToPixel.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define SCREEN_ROWS        200
#define SCREEN_COLUMNS     320
#define ROW_BYTES          40
#define PLANE_BYTES        8000     /* 40 x 200 */
#define PLANES_MAX         5
#define GLYPH_ROWS         8
#define FIRST_GLYPH        0x20     /* the font starts with the space */

#define DRAW_MODE_JAM1     0
#define DRAW_MODE_COMPLEMENT 2

/* pen argument: bit 8 = complement the planes of the colour (bits 0-4) */
#define PEN_COMPLEMENT     0x100
#define PEN_COLOUR         0x1f

/* the timer request */
#define TIMER_UNIT_MICROHZ 0
#define MEMF_PUBLIC_CLEAR  0x10003L /* MEMF_PUBLIC | MEMF_CHIP | MEMF_CLEAR */

/* run-length images (UnpackRleClipped): control bytes */
#define RLE_FILL           0x80     /* with RLE_DATA: literal bytes, alone: one byte repeated */
#define RLE_DATA           0x40     /* alone: bytes with a mask each */
#define RLE_COUNT          0x3f     /* 0 with no flag: end of the row */

/* display state (open_display.c) */
extern int8_t  Colours32;                         /* $738E2 32 colour mode */
extern int8_t  DisplaySuspended;                  /* $738D8 */
extern struct DisplayScreen *GameScreen[2];     /* $77F06 */
extern uint8_t *ScreenPlanes[2][PLANES_MAX];      /* $77F0E */
extern void *ScreenWindow0;                     /* $77F36 */
extern void *ScreenWindow1;                     /* $77F3E */
extern int16_t  ScreenRowWords;                    /* $77F3A */
extern int8_t  DrawBufferIndex;                   /* $755B0 the screen drawn into */
extern int8_t  VisibleScreen;                     /* $755B1 the screen in front */
extern int8_t  DrawHiddenFlag;                    /* $755B2 drawing to the hidden screen */
extern uint16_t Palette[32];                       /* $7398C */

/* drawing position of the blitter routines */
extern uint8_t *DrawAddress;                      /* $77F42 */
extern int16_t  CurrentPlane;                      /* $755AE */
extern struct RastPortData *DrawRastPort;       /* $7559A RastPort of the pen (SetPen) */

/* clipping rectangle (mem_planes.c) */
extern int16_t ClipBottom, ClipTop, ClipRight, ClipLeft;   /* $77DE8... */

/* the 8x8 font: 96 glyphs from the space, then 32 more for the codes
 * below the space when the font file has them */
extern uint8_t FontGlyphs[][GLYPH_ROWS];           /* $73A0D 96 glyphs */
extern uint8_t FontExtraGlyphs[][GLYPH_ROWS];      /* $73D0D 32 glyphs */
extern int8_t  ColourRemapLoaded;                 /* $73A0C the extra glyphs are there */

/* PlotPixel: masks of the last colour drawn, per plane (and, then xor);
 * stored from plane 3 down to plane 0 */
extern struct GlyphMasks GlyphMasks[4];          /* $7559E */
#define GlyphPlaneMask(plane) GlyphMasks[3 - (plane)]
extern int16_t GlyphMaskColour;                          /* $73E10 colour of those masks */

/* the timer */
extern struct TimeRequest *TimerRequest;        /* $755F0 */
extern uint32_t TimerBaseSeconds;                  /* $755EC */
extern uint32_t TimerBaseMicros;                         /* $755E8 */

extern __far char FontExtension[];              /* $5341A */
extern __far char TimerDeviceName[];            /* $54416 */

#define DRAW_PLANES   ScreenPlanes[DrawBufferIndex]
#define OTHER_PLANES  ScreenPlanes[1 - DrawBufferIndex]
#define COLOUR_COUNT  (Colours32 ? 32L : 16L)

/*
 * ResumeDisplay   [$52f3e]
 * Reopens the display if it was closed; resets the clipping.
 */
void ResumeDisplay(void)
{
    if (DisplaySuspended)
        OpenDisplay();
    ResetClipRect();
}

/*
 * CloseDisplay   [$52f4e]
 * Closes windows, screens, the memory blocks and the libraries.
 */
void CloseDisplay(void)
{
    CloseWindow((int32_t)ScreenWindow0);
    CloseWindow((int32_t)ScreenWindow1);
    CloseScreen((int32_t)GameScreen[0]);
    CloseScreen((int32_t)GameScreen[1]);
    FreeAllBlocks();
    CloseLibrary((int32_t)GfxBase);
    CloseLibrary((int32_t)IntuitionBase);
    DisplaySuspended = 1;
}

/*
 * SuspendDisplay   [$52f8e]
 */
void SuspendDisplay(void)
{
    if (!DisplaySuspended)
        CloseDisplay();
}

/*
 * SwapScreensEntry2   [$52f98]
 * Another entry of SwapScreens; nothing calls it.
 */
void SwapScreensEntry2(void)
{
    SwapScreens();
}

/*
 * SwapScreens   [$52f9c]
 * Brings the other screen to the front (the drawing buffer changes with
 * it) and waits for the next timer tick.
 */
void SwapScreens(void)
{
    int32_t ticks;

    VisibleScreen = 1 - VisibleScreen;
    DrawBufferIndex = 1 - DrawBufferIndex;
    ScreenToFront((int32_t)GameScreen[VisibleScreen]);
    ticks = GetTicks();
    while (GetTicks() == ticks)
        ;
}

/*
 * ShowFrontScreen   [$52fe0]
 * The visible game screen to the front again (after a requester).
 */
void ShowFrontScreen(void)
{
    if (!DisplaySuspended)
        ScreenToFront((int32_t)GameScreen[VisibleScreen]);
}

/*
 * CopyHiddenScreen   [$53000]
 * Makes both screens equal: drawing hidden, the drawing buffer is copied
 * to the visible screen; otherwise the hidden screen to the drawing
 * buffer.
 */
void CopyHiddenScreen(void)
{
    int16_t plane;

    if (DrawHiddenFlag) {
        for (plane = 0; plane < 4; plane++)
            MoveMem(DRAW_PLANES[plane], OTHER_PLANES[plane], PLANE_BYTES);
        if (Colours32)
            MoveMem(DRAW_PLANES[4], OTHER_PLANES[4], PLANE_BYTES);
    } else {
        for (plane = 0; plane < 4; plane++)
            MoveMem(OTHER_PLANES[plane], DRAW_PLANES[plane], PLANE_BYTES);
        if (Colours32)
            MoveMem(OTHER_PLANES[4], DRAW_PLANES[4], PLANE_BYTES);
    }
}

/*
 * SwapAndCopyScreen   [$5320a]
 * Swaps the screens, then makes them equal.
 */
void SwapAndCopyScreen(void)
{
    SwapScreens();
    CopyHiddenScreen();
}

/*
 * MergeScreenPlanes   [$53214]
 * Merges the planes of the screen not being drawn into the other one
 * (MergePlanes4/5, a dissolve).
 */
void MergeScreenPlanes(void)
{
    int16_t from;

    if (DrawHiddenFlag)
        from = 1 - DrawBufferIndex;
    else
        from = DrawBufferIndex;
    if (Colours32)
        MergePlanes5(ScreenPlanes[from][0], ScreenPlanes[from][1], ScreenPlanes[from][2],
                     ScreenPlanes[from][3], ScreenPlanes[from][4],
                     ScreenPlanes[1 - from][0], ScreenPlanes[1 - from][1],
                     ScreenPlanes[1 - from][2], ScreenPlanes[1 - from][3],
                     ScreenPlanes[1 - from][4]);
    else
        MergePlanes4(ScreenPlanes[from][0], ScreenPlanes[from][1], ScreenPlanes[from][2],
                     ScreenPlanes[from][3],
                     ScreenPlanes[1 - from][0], ScreenPlanes[1 - from][1],
                     ScreenPlanes[1 - from][2], ScreenPlanes[1 - from][3]);
}

/*
 * SelectDrawBuffer   [$53362]
 * hidden != 0: draw to the hidden screen, 0: to the visible one.
 */
void SelectDrawBuffer(int16_t hidden)
{
    int8_t flag = (int8_t)hidden;

    if (flag)
        flag = 1;
    if (flag != DrawHiddenFlag) {
        DrawHiddenFlag = flag;
        DrawBufferIndex = 1 - DrawBufferIndex;
    }
}

/*
 * DrawingHidden   [$5338a]
 */
int8_t DrawingHidden(void)
{
    return DrawHiddenFlag;
}

/*
 * ReadPaletteFile   [$53392]
 * LoadFromDisk callback of the font file: the 96 glyphs, then (if the
 * file has them) the 32 extra ones.  Returns 1 if the first part was read.
 */
int32_t ReadPaletteFile(int16_t file)
{
    if (FileRead(file, (int32_t)FontGlyphs, 96 * GLYPH_ROWS) != 96 * GLYPH_ROWS)
        return 0;
    if (FileRead(file, (int32_t)FontExtraGlyphs, 32 * GLYPH_ROWS) == 32 * GLYPH_ROWS)
        ColourRemapLoaded = 1;
    return 1;
}

/*
 * LoadPaletteFile   [$533d8]
 * Loads the font name.FON from the disk.
 */
void LoadPaletteFile(int16_t disk, char *name)
{
    char file_name[79];

    strcpy(file_name, name);
    ColourRemapLoaded = 0;
    SetFileExtension(file_name, FontExtension, 1);
    LoadFromDisk((int8_t)disk, (uint8_t *)file_name, 0, (uint8_t *)ReadPaletteFile);
}

/*
 * ColourPlaneMasks   [$5341e]
 * Masks that draw a glyph in one plane: colour holds the foreground in
 * the low nibble and the background in the high one, plane_bit selects
 * the plane.  A pixel becomes (glyph & *and_mask) ^ *xor_mask: the glyph,
 * the inverted glyph or a solid value.
 */
void ColourPlaneMasks(uint16_t *and_mask, uint16_t *xor_mask, int16_t colour, int16_t plane_bit)
{
    int8_t fore = (int8_t)colour & (int8_t)plane_bit;
    int8_t back = (int8_t)((int8_t)colour >> 4) & (int8_t)plane_bit;

    if (fore == back) {
        *and_mask = 0;
        *xor_mask = fore ? 0xffff : 0;
    } else {
        *and_mask = 0xffff;
        *xor_mask = fore ? 0 : 0xffff;
    }
}

/* SAS/C built-in: the value of a register at this point */
extern long __builtin_getreg(int);
#define REG_D0 0

/*
 * PlotPixel   [$53470]
 * Draws character ch of the 8x8 font at (row, column) with colour
 * (foreground low nibble, background high nibble) in the drawing buffer;
 * the column is rounded down to a byte.  The fifth plane (32 colours) is
 * cleared.  Returns 8, the width drawn; off the screen nothing is drawn
 * and the original returns D0 as it was on entry.
 */
int16_t PlotPixel(int16_t row, int16_t column, int16_t ch, int16_t colour)
{
    int16_t entry_d0 = (int16_t)__builtin_getreg(REG_D0);
    int8_t c = (int8_t)ch;
    int8_t col = (int8_t)colour;
    uint8_t *glyph, *p0, *p1, *p2, *p3;
    int16_t offset, n;

    if (row < 0 || column < 0 || row > SCREEN_ROWS - GLYPH_ROWS
            || column > SCREEN_COLUMNS - 8)
        return entry_d0;
    if (c < FIRST_GLYPH) {
        if (ColourRemapLoaded)
            c += 0x60;          /* the extra glyphs follow the 96 */
        else
            c = 0;
    } else {
        c -= FIRST_GLYPH;
    }
    glyph = FontGlyphs[c];
    SetDrawPos(row, column);
    offset = row * ROW_BYTES + (column >> 3);
    if (Colours32) {
        p0 = DRAW_PLANES[4] + offset;
        for (n = GLYPH_ROWS; --n >= 0; p0 += ROW_BYTES)
            *p0 = 0;
    }
    p0 = DRAW_PLANES[0] + offset;
    p1 = DRAW_PLANES[1] + offset;
    p2 = DRAW_PLANES[2] + offset;
    p3 = DRAW_PLANES[3] + offset;
    if (col != GlyphMaskColour) {
        ColourPlaneMasks(&GlyphPlaneMask(0).and_mask, &GlyphPlaneMask(0).xor_mask, col, 1);
        ColourPlaneMasks(&GlyphPlaneMask(1).and_mask, &GlyphPlaneMask(1).xor_mask, col, 2);
        ColourPlaneMasks(&GlyphPlaneMask(2).and_mask, &GlyphPlaneMask(2).xor_mask, col, 4);
        ColourPlaneMasks(&GlyphPlaneMask(3).and_mask, &GlyphPlaneMask(3).xor_mask, col, 8);
        GlyphMaskColour = col;
    }
    for (n = GLYPH_ROWS; --n >= 0; glyph++) {
        *p0 = ((int8_t)*glyph & GlyphPlaneMask(0).and_mask) ^ GlyphPlaneMask(0).xor_mask;
        *p1 = ((int8_t)*glyph & GlyphPlaneMask(1).and_mask) ^ GlyphPlaneMask(1).xor_mask;
        *p2 = ((int8_t)*glyph & GlyphPlaneMask(2).and_mask) ^ GlyphPlaneMask(2).xor_mask;
        *p3 = ((int8_t)*glyph & GlyphPlaneMask(3).and_mask) ^ GlyphPlaneMask(3).xor_mask;
        p0 += ROW_BYTES;
        p1 += ROW_BYTES;
        p2 += ROW_BYTES;
        p3 += ROW_BYTES;
    }
    return GLYPH_ROWS;
}

/* sets the pen of rast port rp: a colour, or complementing its planes */
static void set_pen(struct RastPortData *rp, int16_t pen)
{
    if (pen & PEN_COMPLEMENT) {
        SetDrMd((int32_t)rp, DRAW_MODE_COMPLEMENT);
        rp->mask = pen & PEN_COLOUR;
    } else {
        SetAPen((int32_t)rp, (int32_t)(int16_t)(pen & PEN_COLOUR));
        SetDrMd((int32_t)rp, DRAW_MODE_JAM1);
    }
}

/*
 * FillRect   [$53650]
 * Fills the rectangle from (top, left) to (bottom, right), excluded, in
 * virtual coordinates, clipped, with pen (see SetPen).
 */
void FillRect(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t pen)
{
    struct RastPortData *rp;

    VirtualToPixel(top, left, (uint8_t *)&top, (uint8_t *)&left);
    VirtualToPixel(bottom, right, (uint8_t *)&bottom, (uint8_t *)&right);
    if (top < ClipTop)
        top = ClipTop;
    if (left < ClipLeft)
        left = ClipLeft;
    if (bottom > ClipBottom)
        bottom = ClipBottom;
    if (right > ClipRight)
        right = ClipRight;
    if (top >= bottom || left >= right)
        return;
    rp = &GameScreen[DrawBufferIndex]->rastport;
    set_pen(rp, pen);
    RectFill((int32_t)rp, left, top, (int32_t)right - 1, (int32_t)bottom - 1);
    rp->mask = 0xff;
}

/*
 * SetPen   [$53760]
 * Pen of DrawRect: a colour (bits 0-4), or with bit 8 the complement of
 * the planes set in the colour.
 */
void SetPen(int16_t pen)
{
    DrawRastPort = &GameScreen[DrawBufferIndex]->rastport;
    set_pen(DrawRastPort, pen);
}

/*
 * DrawRect   [$537ce]
 * Fills a rectangle in pixels with the pen of SetPen (no clipping).
 */
void DrawRect(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    RectFill((int32_t)DrawRastPort, left, top, (int32_t)right - 1, (int32_t)bottom - 1);
}

/*
 * SetWriteMaskAll   [$537f8]
 * After a complementing pen: all planes written again.
 */
void SetWriteMaskAll(void)
{
    DrawRastPort->mask = 0xff;
}

/*
 * ScrollScreenRows   [$53804]
 * Scrolls the full-width rows top..bottom of the drawing buffer by dy
 * rows (dy > 0: up) and fills the rows left free with colour fill (none
 * if fill < 0).  Sic: when scrolling down, the fifth plane gets a copy of
 * the wrong rows.
 */
void ScrollScreenRows(int16_t top, int16_t bottom, int16_t dy, int16_t fill)
{
    int16_t from, to;

    if (dy > 0) {
        from = top + dy;
        to = top;
        ScrollPlanes(DRAW_PLANES[0], DRAW_PLANES[1], DRAW_PLANES[2], DRAW_PLANES[3],
                     from * ROW_BYTES, to * ROW_BYTES, bottom - from + 1, ROW_BYTES);
        if (Colours32)
            MoveMem(DRAW_PLANES[4] + (int16_t)(from * ROW_BYTES),
                    DRAW_PLANES[4] + (int16_t)(to * ROW_BYTES),
                    (bottom - from) * ROW_BYTES + ROW_BYTES);
    } else {
        from = bottom + dy;
        to = bottom;
        ScrollPlanes(DRAW_PLANES[0], DRAW_PLANES[1], DRAW_PLANES[2], DRAW_PLANES[3],
                     from * ROW_BYTES, to * ROW_BYTES, top - from + 1, -ROW_BYTES);
        if (Colours32)
            MoveMem(DRAW_PLANES[4] + (int16_t)(top * ROW_BYTES),
                    DRAW_PLANES[4] + (int16_t)((top - dy) * ROW_BYTES),
                    (top - from) * ROW_BYTES + ROW_BYTES);
    }
    if (fill >= 0) {
        if (dy > 0)
            FillRect(bottom - dy, 0, bottom, ScreenWidth(), fill);
        else
            FillRect(top, 0, top - dy, ScreenWidth(), fill);
    }
}

/*
 * ScrollArea   [$539f4]
 * Scrolls the rectangle (top, left)-(bottom, right) so that its corner
 * goes to (to_row, to_column), virtual coordinates; the area left free
 * gets colour fill.  Full-width areas scrolled vertically use
 * ScrollScreenRows, the others ScrollRaster.
 */
void ScrollArea(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t to_row, int16_t to_column,
                int16_t fill)
{
    struct RastPortData *rp;

    VirtualToPixel(top, left, (uint8_t *)&top, (uint8_t *)&left);
    VirtualToPixel(bottom, right, (uint8_t *)&bottom, (uint8_t *)&right);
    VirtualOffsetToPixel(top, left, to_row, to_column, (uint8_t *)&to_row, (uint8_t *)&to_column);
    to_row -= top;              /* now the distances */
    to_column -= left;
    top = MaxWord(0, top);
    left = MaxWord(0, left);
    bottom = MinWord(bottom, ScreenHeight());
    right = MinWord(right, ScreenWidth());
    if (top >= bottom || left >= right)
        return;
    if (to_column == 0 && left == 0 && ScreenWidth() == right) {
        ScrollScreenRows(top, bottom, to_row, fill);
    } else {
        rp = &GameScreen[DrawBufferIndex]->rastport;
        SetBPen((int32_t)rp, (int32_t)(int16_t)(fill & PEN_COLOUR));
        ScrollRaster((int32_t)rp, to_column, to_row, left, top, (int32_t)right - 1, (int32_t)bottom - 1);
    }
}

/*
 * BlitScreenBox   [$53b3a]
 * Copies the rectangle (virtual coordinates, whole bytes) from the other
 * screen to the drawing buffer: with the blitter when it is made of whole
 * words, byte by byte otherwise.
 */
void BlitScreenBox(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    int16_t rows, bytes;

    VirtualToPixel(top, left, (uint8_t *)&top, (uint8_t *)&left);
    VirtualToPixel(bottom, right, (uint8_t *)&bottom, (uint8_t *)&right);
    rows = bottom - top;
    bytes = ((right + 7) >> 3) - (left >> 3);
    if (rows <= 0 || bytes <= 0)
        return;
    SetDrawPos(top, left);
    if (!(bytes & 1) && !(left & 8)) {
        SelectPlane(0);
        BlitCopy(OTHER_PLANES[0], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(1);
        BlitCopy(OTHER_PLANES[1], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(2);
        BlitCopy(OTHER_PLANES[2], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(3);
        BlitCopy(OTHER_PLANES[3], rows, bytes, ROW_BYTES - bytes);
        if (Colours32) {
            SelectPlane(4);
            BlitCopy(OTHER_PLANES[4], rows, bytes, ROW_BYTES - bytes);
        }
    } else {
        SelectPlane(0);
        PutScreenBlock(OTHER_PLANES[0], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(1);
        PutScreenBlock(OTHER_PLANES[1], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(2);
        PutScreenBlock(OTHER_PLANES[2], rows, bytes, ROW_BYTES - bytes);
        SelectPlane(3);
        PutScreenBlock(OTHER_PLANES[3], rows, bytes, ROW_BYTES - bytes);
        if (Colours32) {
            SelectPlane(4);
            PutScreenBlock(OTHER_PLANES[4], rows, bytes, ROW_BYTES - bytes);
        }
    }
}

/*
 * LoadPalette   [$53d88]
 * Loads Palette into both screens: 16 colours (20 with extra), or 32.
 */
void LoadPalette(int16_t extra)
{
    int8_t more = (int8_t)extra;

    LoadRGB4((int32_t)&GameScreen[0]->viewport, (int32_t)Palette,
             Colours32 ? 32L : more ? 20L : 16L);
    LoadRGB4((int32_t)&GameScreen[1]->viewport, (int32_t)Palette,
             Colours32 ? 32L : more ? 20L : 16L);
}

/*
 * SetPaletteColour   [$53dee]
 * Sets one colour (RGB4) and reloads the palette.
 */
void SetPaletteColour(int16_t index, int16_t rgb)
{
    Palette[MinWord(index, 31)] = rgb;
    LoadPalette(index > 15);
}

/*
 * ConvertPalette   [$53e28]
 * Palette from 8-bit RGB triplets: each component rounded to 4 bits.
 */
void ConvertPalette(uint8_t *rgb)
{
    int16_t i;
    uint16_t colour;

    for (i = 0; i < (Colours32 ? 32 : 16); i++) {
        colour = (int16_t)(*rgb++ + 8) / 17 << 8;
        colour += (int16_t)(*rgb++ + 8) / 17 << 4;
        colour += (int16_t)(*rgb++ + 8) / 17;
        Palette[i] = colour;
    }
}

/*
 * SetPalette   [$53e88]
 */
void SetPalette(uint8_t *rgb)
{
    ConvertPalette(rgb);
    LoadPalette(0);
}

/*
 * SetPaletteSwap   [$53e98]
 * The new palette goes to the hidden screen, the screens are swapped and
 * the other one gets it too.
 */
void SetPaletteSwap(uint8_t *rgb)
{
    ConvertPalette(rgb);
    LoadRGB4((int32_t)&GameScreen[1 - VisibleScreen]->viewport, (int32_t)Palette, COLOUR_COUNT);
    SwapScreens();
    LoadRGB4((int32_t)&GameScreen[1 - VisibleScreen]->viewport, (int32_t)Palette, COLOUR_COUNT);
}

/*
 * PaletteHookNop   [$53f10]
 */
void PaletteHookNop(void)
{
}

/*
 * ScreenHeight   [$53f12]
 */
int16_t ScreenHeight(void)
{
    return SCREEN_ROWS;
}

/*
 * ScreenWidth   [$53f18]
 */
int16_t ScreenWidth(void)
{
    return SCREEN_COLUMNS;
}

/*
 * PixelByteShift   [$53f1e]
 * Pixels per byte as a shift: 8 = 1 << 3.
 */
int16_t PixelByteShift(void)
{
    return 3;
}

/*
 * PlaneCount   [$53f22]
 */
int16_t PlaneCount(void)
{
    return Colours32 ? 5 : 4;
}

/*
 * PaletteLockedStub   [$53f30]
 */
int8_t PaletteLockedStub(void)
{
    return 0;
}

/*
 * SelectPlane   [$53f34]
 * The drawing position moves to the same place in another plane.
 */
void SelectPlane(int16_t plane)
{
    int32_t offset = DrawAddress - DRAW_PLANES[CurrentPlane];

    CurrentPlane = plane;
    DrawAddress = DRAW_PLANES[CurrentPlane] + offset;
}

/*
 * SetDrawPos   [$53f88]
 * The drawing position: (row, column) of the current plane.
 */
void SetDrawPos(int16_t row, int16_t column)
{
    DrawAddress = DRAW_PLANES[CurrentPlane] + ((int32_t)(int16_t)(row * ROW_BYTES) + (column >> 3));
}

/*
 * DrawPosAddr   [$53fc2]
 * The drawing position rounded down to a word.
 */
int32_t DrawPosAddr(void)
{
    return (int32_t)DrawAddress & ~1L;
}

/*
 * GetScreenBlock   [$53fcc]
 * Copies rows x bytes (whole words) from the drawing position to dest.
 */
void GetScreenBlock(uint16_t *dest, int16_t rows, int16_t bytes)
{
    uint16_t *row, *src;
    int16_t words = bytes >> 1;
    int16_t n;

    row = (uint16_t *)DrawPosAddr();
    while (--rows >= 0) {
        src = row;
        for (n = words; --n >= 0; )
            *dest++ = *src++;
        row += ScreenRowWords;
    }
}

/*
 * PutScreenBlock   [$54008]
 * Copies rows x bytes from src (skip bytes after each row) to the drawing
 * position.
 */
void PutScreenBlock(uint8_t *src, int16_t rows, int16_t bytes, int16_t skip)
{
    uint8_t *dst = DrawAddress;
    int16_t next_row = ScreenRowWords + ScreenRowWords - bytes;
    int16_t n;

    while (--rows >= 0) {
        for (n = bytes; --n >= 0; )
            *dst++ = *src++;
        src += skip;
        dst += next_row;
    }
}

/*
 * DrawPackedImage   [$5404a]
 * Draws a packed image at the drawing position with DrawPacked4Planes or
 * DrawPacked5Planes.
 */
void DrawPackedImage(uint8_t *image, int16_t p2, int16_t p3, int16_t bytes, int16_t p5, int16_t planes)
{
    if (planes == 4)
        DrawPacked4Planes(image, p2, DRAW_PLANES,
                          (int16_t)(DrawAddress - DRAW_PLANES[CurrentPlane]), p3, bytes, p5,
                          ScreenRowWords + ScreenRowWords - bytes);
    else
        DrawPacked5Planes(image, p2, DRAW_PLANES,
                          (int16_t)(DrawAddress - DRAW_PLANES[CurrentPlane]), p3, bytes, p5,
                          ScreenRowWords + ScreenRowWords - bytes);
}

/*
 * PutMaskedBlock   [$54116]
 * Copies rows x bytes from src to the drawing position where mask has
 * bits set: screen = (screen & ~mask) ^ src (src is already masked).
 */
void PutMaskedBlock(uint8_t *src, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip)
{
    uint8_t *dst = DrawAddress;
    int16_t next_row = ScreenRowWords + ScreenRowWords - bytes;
    int16_t n;

    while (--rows >= 0) {
        for (n = bytes; --n >= 0; dst++)
            *dst = (*dst & ~(int16_t)(int8_t)*mask++) ^ (int8_t)*src++;
        mask += skip;
        src += skip;
        dst += next_row;
    }
}

/*
 * BlitHookNop   [$54178]
 */
void BlitHookNop(void)
{
}

/* skips the run-length codes up to the end of a row */
static void rle_skip_row(uint8_t **ctrl, uint8_t **data)
{
    uint8_t c;

    for (;;) {
        c = *(*ctrl)++;
        if (c & RLE_FILL) {
            if (c & RLE_DATA)
                *data += c & RLE_COUNT;
            else
                (*data)++;
        } else if (c & RLE_DATA) {
            c &= RLE_COUNT;
            *ctrl += c;
            *data += c;
        } else if (c == 0) {
            return;
        }
    }
}

/*
 * UnpackRleClipped   [$5417a]
 * Draws a run-length image at the drawing position (one plane), clipped:
 * skip_rows rows and skip_columns bytes of each row are left out, then
 * rows x width bytes are drawn.  Control bytes (ctrl): RLE_FILL|RLE_DATA+n
 * n bytes of data; RLE_FILL+n one data byte n times; RLE_DATA+n n data
 * bytes, each through a mask byte that follows in ctrl; n alone: n bytes
 * left as they are; 0: end of the row.
 */
void UnpackRleClipped(int16_t skip_rows, int16_t rows, int16_t skip_columns, int16_t width, uint8_t *ctrl,
                      uint8_t *data)
{
    uint8_t *dst, *row_start;
    uint8_t c, value, mask;
    int16_t n, left;

    while (--skip_rows >= 0)
        rle_skip_row(&ctrl, &data);
    dst = DrawAddress;
    while (--rows >= 0) {
        row_start = dst;
        /* the runs before the first column drawn */
        left = skip_columns;
        for (;;) {
            c = *ctrl++;
            n = c & RLE_COUNT;
            if (c & RLE_FILL) {
                if (c & RLE_DATA) {
                    if (n > left) {
                        data += left;
                        n -= left;
                        break;
                    }
                    data += n;
                    left -= n;
                } else {
                    if (n > left) {
                        n -= left;
                        break;
                    }
                    data++;
                    left -= n;
                }
            } else if (c & RLE_DATA) {
                if (n > left) {
                    n -= left;
                    ctrl += left;
                    data += left;
                    break;
                }
                left -= n;
                ctrl += n;
                data += n;
            } else {
                if (n == 0)
                    break;
                if (n > left) {
                    n -= left;
                    break;
                }
                left -= n;
            }
        }
        /* the visible part: run c with n bytes left */
        left = width;
        for (;;) {
            if (c & RLE_FILL) {
                if (c & RLE_DATA) {
                    if (n > left) {
                        n -= left;
                        while (--left >= 0)
                            *dst++ = *data++;
                        data += n;
                        break;
                    }
                    left -= n;
                    while (--n >= 0)
                        *dst++ = *data++;
                } else {
                    value = *data++;
                    if (n > left) {
                        while (--left >= 0)
                            *dst++ = value;
                        break;
                    }
                    left -= n;
                    while (--n >= 0)
                        *dst++ = value;
                }
            } else if (c & RLE_DATA) {
                if (n > left) {
                    n -= left;
                    while (--left >= 0) {
                        mask = *ctrl++;
                        *dst = (*dst & ~mask) | (*data++ & mask);
                        dst++;
                    }
                    data += n;
                    ctrl += n;
                    break;
                }
                left -= n;
                while (--n >= 0) {
                    mask = *ctrl++;
                    *dst = (*dst & ~mask) | (*data++ & mask);
                    dst++;
                }
            } else {
                if (n == 0) {
                    ctrl--;             /* the end of the row is read again below */
                    break;
                }
                if (n > left)
                    break;
                left -= n;
                dst += n;
            }
            c = *ctrl++;
            n = c & RLE_COUNT;
        }
        rle_skip_row(&ctrl, &data);
        dst = row_start + ((int32_t)ScreenRowWords + ScreenRowWords);
    }
}

/*
 * OpenTimer   [$5439a]
 * Opens the timer device, reads the system time as the base of the game
 * clock, starts the music task.
 */
void OpenTimer(void)
{
    TimerRequest = (struct TimeRequest *)AllocMem(sizeof(struct TimeRequest), MEMF_PUBLIC_CLEAR);
    TimerRequest->node_type = NT_MESSAGE;
    TimerRequest->node_pri = 0;
    TimerRequest->reply_port = CreatePort(NULL, 0);
    OpenDevice((int32_t)TimerDeviceName, TIMER_UNIT_MICROHZ, (int32_t)TimerRequest, 0);
    TimerRequest->command = TR_GETSYSTIME;
    DoIO((int32_t)TimerRequest);
    TimerBaseSeconds = TimerRequest->seconds;
    TimerBaseMicros = TimerRequest->micros;
    StartMusicTask();
}

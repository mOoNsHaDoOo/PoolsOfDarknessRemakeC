/* screen_text.c - module m2c418 ($2C418-$2CDE2) of the original program.
 *
 * Drawing pictures and text on the screen: frames of a picture at a cell
 * or at a point, mirrored frames, the picture whose palette is shown, the
 * palette fades, copies of glib entries between pictures, saving and
 * restoring a small screen area (under a missile), and printing text at a
 * text cell (the status line at row 24 gets a box around it).
 * Coordinates are "virtual": 8000 + 4 * cell (rows first).
 * The strings of the module stay in assembler, among them $2CDBC
 * (FmtPrintChar), the format "%c" of PrintCharAt, which the disassembler
 * took for an instruction.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"
#include "pod_vars.h"

extern struct PictureSlot *CurrentPicture;   /* $74D78 picture whose palette is shown */
extern int32_t CurrentPictureSize;                   /* $721B4 size of its resource when chosen */
extern uint8_t PicturePalette[0x60];       /* $74D18 32 colours, R G B */
extern uint8_t PaletteChanged;             /* $721B3 */
extern uint8_t DrawingOnHidden;            /* $721B1 drawing on the hidden screen until
                                              UpdateScreen */
extern uint8_t DrawMode;                   /* $721B2 2: drawing animations (no updates) */
extern struct SavedPlane SavedScreenArea[];  /* $74A48 saved screen area, one block per plane */

extern __far char FmtIndirect[];         /* $2CD3C "%r": format and argument list */
extern __far char FmtPrintText[];        /* $2CD3F "%s" */
extern __far char MsgPunctuation[];      /* $2CDDA */


/* the glib of a picture */
#define GLIB(pic)  ResourceAddr((pic)->resource)

/* the palette of entry n of a glib */
#define ENTRY_PALETTE(glib, n) \
    (((struct GlibPaletteEntry *)GlibEntryAddr((glib), (n)))->colours)

#define VIRTUAL(cell)    ((cell) * 4 + VIRTUAL_ORIGIN)    /* text cell to virtual coordinate */
#define VIRTUAL_MAP(n)   ((n) * 4 + 0x1f44)     /* third of a map cell (one cell in) */

#define PALETTE_SIZE     0x60
#define DRAW_ANIMATION   2

/*
 * PictureFrameCount   [$2c418]
 * Number of frames (glib entries) of the picture.
 */
int8_t PictureFrameCount(struct PictureSlot *pic)
{
    return (int8_t)GlibCount(GLIB(pic));
}

/*
 * DrawFrameHiddenAtCell   [$2c42e]
 * Draws frame of the picture on the hidden screen (DrawOnHiddenScreen,
 * the visible one copied to it first), at a third of cell of the combat
 * or overland map; the next UpdateScreen shows it.
 */
void DrawFrameHiddenAtCell(int16_t x, int16_t y, int16_t frame, int16_t unused,
                           struct PictureSlot *pic)
{
    DrawOnHiddenScreen(1);
    DrawResourcePicture(VIRTUAL_MAP(y), VIRTUAL_MAP(x), pic->resource, frame);
}

/*
 * DrawFrameHiddenAt   [$2c462]
 * Draws frame of the picture on the hidden screen (DrawOnHiddenScreen,
 * the visible one copied to it first) at x, y (virtual coordinates); the
 * next UpdateScreen shows it.
 */
void DrawFrameHiddenAt(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic)
{
    DrawOnHiddenScreen(1);
    DrawResourcePicture(y, x, pic->resource, (uint8_t)frame);
}

/*
 * DrawFrameAt   [$2c48a]
 * Draws frame of the picture at x, y (virtual coordinates) on the
 * current draw buffer.  Nothing calls it.
 */
void DrawFrameAt(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic)
{
    DrawResourcePicture(y, x, pic->resource, (uint8_t)frame);
}

/*
 * MirrorPictureFrame   [$2c4a8]
 * Mirrors a frame of the picture left to right, in place.
 */
void MirrorPictureFrame(struct PictureSlot *pic, int16_t frame)
{
    MirrorImage(GLIB(pic), (uint8_t)frame);
}

/*
 * DrawPictureAtCell   [$2c4c6]
 * The frame of the picture's entry at a text cell.
 */
void DrawPictureAtCell(int16_t column, int16_t row, struct PictureSlot *pic)
{
    DrawResourcePicture(VIRTUAL(row), VIRTUAL(column), pic->resource, pic->entry);
}

/*
 * DrawPictureFrameAtCell   [$2c4f8]
 * Draws frame of the picture at a text cell.
 */
void DrawPictureFrameAtCell(int16_t column, int16_t row, int16_t frame, struct PictureSlot *pic)
{
    DrawResourcePicture(VIRTUAL(row), VIRTUAL(column), pic->resource, frame);
}

/*
 * FindPictureFrameId   [$2c522]
 * Looks up id in the picture's glib (GlibFindId).  (The original leaves
 * the index found in d0; it is declared void.)
 * Never called by the game (docs/UNUSED.md).
 */
void FindPictureFrameId(struct PictureSlot *pic, int16_t id)
{
    GlibFindId(GLIB(pic), id);
}

/*
 * DrawOnHiddenScreen   [$2c53c]
 * Further drawing goes to the hidden screen (copying the visible one to
 * it first when asked), until UpdateScreen brings it to the front;
 * nothing changes when already there or while animating.
 */
void DrawOnHiddenScreen(int16_t copy_visible)
{
    if (DrawingOnHidden || DrawMode == DRAW_ANIMATION)
        return;
    if ((int8_t)copy_visible)
        CopyVisibleToHidden();
    SelectDrawBuffer(0);
    DrawingOnHidden = 1;
}

/*
 * SetDrawMode   [$2c564]
 * Entering the animation mode shows first what was drawn.
 */
void SetDrawMode(int16_t mode)
{
    if ((int8_t)mode == DRAW_ANIMATION)
        UpdateScreen();
    DrawMode = (uint8_t)mode;
}

/*
 * SetCurrentPicture   [$2c57e]
 * The picture whose palette the screen uses: its palette (entry 0) is
 * copied into PicturePalette when it changes.
 */
void SetCurrentPicture(struct PictureSlot *pic)
{
    int32_t size;

    size = (pic != NULL) ? ResourceSize(pic->resource) : -1;
    if (CurrentPicture == pic && size == CurrentPictureSize)
        return;
    PaletteChanged = 1;
    CurrentPicture = pic;
    CurrentPictureSize = size;
    if (pic != NULL)
        MoveMem(ENTRY_PALETTE(GLIB(CurrentPicture), 0), PicturePalette,
                PALETTE_SIZE);
}

/*
 * UpdateScreen   [$2c5e8]
 * Shows what was drawn, unless animating: with a changed palette, the
 * palette of the game (resource 0) with colours 1-3 and 19-31 of the
 * current picture; after DrawOnHiddenScreen, the hidden screen is brought
 * to the front (SwapScreens, or SetPaletteSwap / LoadResourcePalette with
 * swap for a changed palette) and the drawing goes back to the visible
 * screen.  (The original passes SetPaletteSwap a second word, 0,
 * that it does not read.)
 */
void UpdateScreen(void)
{
    uint8_t palette[PALETTE_SIZE];
    int16_t colour, rgb;

    if (DrawMode != 0)
        return;
    if (PaletteChanged && CurrentPicture != NULL) {
        MoveMem(ENTRY_PALETTE(ResourceAddr(0), 0), palette, PALETTE_SIZE);
        for (colour = 1; colour < 32; colour++) {
            for (rgb = 0; rgb < 3; rgb++)
                palette[colour * 3 + rgb] = PicturePalette[colour * 3 + rgb];
            if (colour == 3)
                colour = 18;
        }
    }
    if (DrawingOnHidden) {
        if (!PaletteChanged)
            SwapScreens();
        else if (CurrentPicture != NULL)
            SetPaletteSwap(palette);
        else
            LoadResourcePalette(0, 0, 1, 1);
        SelectDrawBuffer(1);
        DrawingOnHidden = 0;
    } else if (PaletteChanged) {
        if (CurrentPicture != NULL)
            SetPalette(palette);
        else
            LoadResourcePalette(0, 0, 0);
    }
    PaletteChanged = 0;
}

/*
 * FadeToPicturePalette   [$2c6f0]
 * Fades the screen to the palette of the picture's entry (to black for
 * none).
 */
void FadeToPicturePalette(struct PictureSlot *pic)
{
    uint8_t palette[PALETTE_SIZE];

    if (pic != NULL)
        MoveMem(ENTRY_PALETTE(GLIB(pic), pic->entry), palette, PALETTE_SIZE);
    else
        SetMem(palette, PALETTE_SIZE, 0);
    FadePalette(PicturePalette, palette, 0x48);
    MoveMem(palette, PicturePalette, PALETTE_SIZE);
    PaletteChanged = 1;
}

/*
 * SetPicturePalette   [$2c76c]
 * The palette of the picture's entry, at once (the original passes
 * SetPaletteSwap a second word, 1, that it does not read) or fading
 * through black.
 */
void SetPicturePalette(int16_t fade, struct PictureSlot *pic)
{
    uint8_t palette[PALETTE_SIZE];

    if ((int8_t)fade) {
        FadeToPicturePalette(NULL);
        SwapScreens();
        FadeToPicturePalette(pic);
        return;
    }
    MoveMem(ENTRY_PALETTE(GLIB(pic), pic->entry), palette, PALETTE_SIZE);
    SetPaletteSwap(palette);
    MoveMem(palette, PicturePalette, PALETTE_SIZE);
    PaletteChanged = 1;
}

/*
 * TranslatePictureColours   [$2c7e4]
 * Recolours a frame of the picture through the pen table (one entry per
 * pen).
 */
void TranslatePictureColours(uint8_t *table, int16_t frame, struct PictureSlot *pic)
{
    TranslateImageColours(GLIB(pic), frame, table);
}

/*
 * CopyGlibEntry   [$2c804]
 * Copies an entry of a picture (by index, or by id with by_id) into entry
 * dst_frame of another, growing it when needed (always for entries below
 * $94).  Without a source picture the entry is emptied.
 */
void CopyGlibEntry(struct PictureSlot *src, int16_t frame, int16_t by_id, struct PictureSlot *dst,
                   int16_t dst_frame)
{
    int16_t entry;
    int32_t size;
    uint8_t *to, *from;

    if (src == NULL) {
        GlibResizeItem(dst->resource, (uint8_t)dst_frame, 0);
        return;
    }
    if ((int8_t)by_id)
        entry = GlibFindId(GLIB(src), (uint8_t)frame);
    else
        entry = (uint8_t)frame;
    size = GlibEntrySize(GLIB(src), entry);
    if ((uint8_t)dst_frame < 0x94 ||
        GlibEntrySize(GLIB(dst), (uint8_t)dst_frame) < size)
        GlibResizeItem(dst->resource, (uint8_t)dst_frame, size);
    to = GlibEntryAddr(GLIB(dst), (uint8_t)dst_frame);
    from = GlibEntryAddr(GLIB(src), entry);
    MoveMem(from, to, (int16_t)size);
}

/*
 * ClearPictureSlots   [$2c8d6]
 * Marks the 16 picture slots as empty (no resource).
 */
void ClearPictureSlots(void)
{
    int16_t slot = 0;

    do {
        PictureSlots[slot].resource = -1;
        slot++;
    } while (slot < 16);
}

/*
 * FillHalfCellRect   [$2c900]
 * Fills a rectangle of the map: the column first, columns in thirds of
 * a cell (VIRTUAL_MAP), rows in pixels from 8 (halves of a virtual unit).
 */
void FillHalfCellRect(int16_t column, int16_t row, int16_t width, int16_t height, int16_t colour)
{
    FillRect(((row + 8) >> 1) + VIRTUAL_ORIGIN, VIRTUAL_MAP(column),
             ((uint16_t)(height + row + 8) >> 1) + VIRTUAL_ORIGIN, VIRTUAL_MAP(width + column),
             (uint8_t)colour);
}

/* the size of the area in pixels and bytes, for SaveScreenArea and
 * RestoreScreenArea: y and x become pixels (x on a word boundary in
 * 8-pixel mode), *rows the pixel rows, *width the bytes of a line */
static void screen_area(int16_t *y, int16_t *x, int16_t height, int16_t *width, int16_t *rows)
{
    VirtualToPixel(*y, *x, y, x);
    if (PixelByteShift() == 3)
        *x &= 0xfff0;
    VirtualToPixel(height + VIRTUAL_ORIGIN, *width + VIRTUAL_ORIGIN, rows, width);
    *width = (*width >> 3) << (3 - PixelByteShift());
    if (*width & 1)
        (*width)++;
}

/*
 * SaveScreenArea   [$2c956]
 * Saves a screen area (at most $90 bytes a plane) to SavedScreenArea.
 */
void SaveScreenArea(int16_t y, int16_t x, int16_t height, int16_t width)
{
    int16_t rows;
    int16_t plane;

    screen_area(&y, &x, height, &width, &rows);
    SetDrawPos(y, x);
    for (plane = 0; plane < PlaneCount(); plane++) {
        SelectPlane(plane);
        GetScreenBlock(SavedScreenArea[plane].bytes, rows, width);
    }
}

/*
 * RestoreScreenArea   [$2ca12]
 * Puts back the screen area saved by SaveScreenArea (same arguments).
 */
void RestoreScreenArea(int16_t y, int16_t x, int16_t height, int16_t width)
{
    int16_t rows;
    int16_t plane;

    screen_area(&y, &x, height, &width, &rows);
    SetDrawPos(y, x);
    for (plane = 0; plane < PlaneCount(); plane++) {
        SelectPlane(plane);
        PutScreenBlock(SavedScreenArea[plane].bytes, rows, width, 0);
    }
}

/*
 * BackdropHookNop   [$2cad0]
 * Empty function called while drawing (a hook of the PC version).
 */
void BackdropHookNop(void)
{
}

/*
 * ScreenTextStub   [$2cad2]
 * Empty; nothing calls it.
 */
void ScreenTextStub(void)
{
}

/*
 * ViewHookNop1   [$2cad4]
 * Empty hook called after the area view is drawn when the backdrop
 * changed (PC version).
 */
void ViewHookNop1(void)
{
}

/*
 * ViewHookNop2   [$2cad6]
 * Empty hook called after the area view is drawn when the backdrop
 * changed (PC version).
 */
void ViewHookNop2(void)
{
}

/*
 * LastInputAccepted   [$2cad8]
 * Whether the last text input was confirmed (not left with Esc).
 */
int8_t LastInputAccepted(void)
{
    return (int8_t)InputAccepted;
}

/*
 * InitMessageWindow   [$2cae0]
 * The first message window: the bottom line of the screen, its colours
 * and the beep before waiting.
 */
void InitMessageWindow(void)
{
    PushMessageWindow(0x1f9e, 1);
    SetMessageColour(COLOUR_PAIR(COLOUR_NORMAL, BACKGROUND_LOW));
    SetMessageBeep(1);
}

/*
 * PrintAt   [$2cb00]
 * Prints formatted text at a text cell in a colour on a background.
 * Without a background, rows from 23 get the background of the lower
 * window (and colour 6 becomes 10).  The status line (row 24) is printed
 * one column right in a box drawn around it; in combat row 23 one column
 * right on a filled line.
 */
void PrintAt(int16_t column, int16_t row, int16_t colour, int16_t background, char *format, ...)
{
    char text[41];
    va_list args;
#ifdef POD_HOST
    struct FormatArgs packed;
#endif
    int16_t text_y;
    int16_t top, left, right, bottom, length, scratch;
    uint8_t col = (uint8_t)column;
    uint8_t line = (uint8_t)row;
    uint8_t fg = (uint8_t)colour;
    uint8_t bg = (uint8_t)background;

    va_start(args, format);
    FormatTo(text, FmtIndirect, format, FORMAT_VA(packed, args));
    va_end(args);
    UpdateScreen();
    if (bg == 0) {
        if (line >= MESSAGE_ROW) {
            bg = BACKGROUND_LOW;
            if (fg == BACKGROUND_LOW)
                fg = COLOUR_NORMAL;
            else if (fg == COLOUR_NORMAL)
                fg = COLOUR_NORMAL;
        } else {
            bg = 0;
        }
    }
    if (line == STATUS_ROW) {
        VirtualToPixel(0x1f9e, VIRTUAL_ORIGIN, &text_y, &top);
        text_y++;
        col++;
        VirtualToPixel(text_y, 0, &top, &length);
        VirtualToPixel(0x1fa2, VIRTUAL(col), &bottom, &left);
        bottom++;
        length = strlen(text);
        VirtualToPixel(0, VIRTUAL(col + length), &scratch, &right);
        FillRect(top - 2, left - 1, top - 1, right + 1, 0);
        FillRect(top - 1, left, top, right, bg);
        FillRect(top - 1, left - 1, bottom, left, 0);
        FillRect(top - 1, right, bottom, right + 1, 0);
        FillRect(bottom, left - 1, bottom + 1, right + 1, 0);
    } else if (GameMode == GM_COMBAT && line == MESSAGE_ROW) {
        text_y = 0x1f99;
        col++;
        VirtualToPixel(text_y, VIRTUAL(col), &bottom, &left);
        length = strlen(text);
        FillRect(bottom - 1, VIRTUAL(col), bottom, VIRTUAL(col + length), bg);
    } else {
        text_y = VIRTUAL(line);
    }
    PrintAtColour(text_y, VIRTUAL(col), bg * 16 + fg, FmtPrintText, text);
}

/*
 * PrintCharAt   [$2cd42]
 * Prints a character count times from a text cell, in a colour on a
 * background (by default that of the row, as PrintAt).
 */
void PrintCharAt(int16_t column, int16_t row, int16_t colour, int16_t background, int16_t count,
                 int16_t ch)
{
    int16_t y, x;
    int16_t i;
    uint8_t bg = (uint8_t)background;

    y = VIRTUAL((uint8_t)row);
    x = VIRTUAL((uint8_t)column);
    if (bg == 0)
        bg = ((uint8_t)row >= MESSAGE_ROW) ? BACKGROUND_LOW : 0;
    for (i = 0; i < (uint8_t)count; i++)
        PrintAtColour(y, i * 4 + x, bg * 16 + (uint8_t)colour, FmtPrintChar, (uint16_t)(uint8_t)ch);
}

/*
 * IsPunctuation   [$2cdc0]
 * True when ch is one of the characters of MsgPunctuation.  (A character
 * not in the list makes the original read address 0.)
 */
int8_t IsPunctuation(int16_t ch)
{
    return *FindCharPtr(MsgPunctuation, (int8_t)ch);
}

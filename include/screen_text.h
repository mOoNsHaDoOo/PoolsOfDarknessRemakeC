/* screen_text.h - module m2c418 ($2C418-$2CDE2): pictures and text on the
 * screen.  Hand-written interface of src/screen_text.c.
 * struct PictureSlot: include/load_picture.h. */
#ifndef POD_SCREEN_TEXT_H
#define POD_SCREEN_TEXT_H

/* text cells of the screen */
#define TEXT_COLUMNS     40
#define TEXT_ROWS        25

/* text rows */
#define MESSAGE_ROW      0x17
#define STATUS_ROW       0x18
#define BACKGROUND_LOW   6      /* background of the rows from MESSAGE_ROW */

/* text colours (pens; with a background: pen + 16 * background) */
#define COLOUR_NORMAL    10     /* the usual text */
#define COLOUR_WHITE     0x0f   /* highlighted text, headers, selected lines */
#define COLOUR_WARNING   4      /* errors, warnings and questions; hit points
                                   below the maximum, characters out of the fight */
#define COLOUR_BLACK_ON_WHITE 0xf0  /* pen 0 on 15: the error line, gadgets with colour 0 */

/* an entry of a picture glib: its 32-colour palette after 8 bytes */
struct GlibPaletteEntry {
    uint8_t header[8];
    uint8_t colours[0x60];              /* R G B of colours 0..31 */
};

/* one plane of the screen area saved by SaveScreenArea (SavedScreenArea,
 * $74A48) */
struct SavedPlane {
    uint8_t bytes[0x90];
};

int8_t PictureFrameCount(struct PictureSlot *pic);
void DrawFrameFrontAtCell(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic);
void DrawFrameFrontAt(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic);
void DrawFrameAt(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic);
void MirrorPictureFrame(struct PictureSlot *pic, int16_t frame);
void DrawPictureAtCell(int16_t column, int16_t row, struct PictureSlot *pic);
void DrawPictureFrameAtCell(int16_t column, int16_t row, int16_t frame, struct PictureSlot *pic);
void FindPictureFrameId(struct PictureSlot *pic, int16_t id);
void DrawOnFrontScreen(int16_t copy_hidden);
void SetDrawMode(int16_t mode);
void SetCurrentPicture(struct PictureSlot *pic);
void UpdateScreen(void);
void FadeToPicturePalette(struct PictureSlot *pic);
void SetPicturePalette(int16_t fade, struct PictureSlot *pic);
void TranslatePictureColours(uint8_t *table, int16_t frame, struct PictureSlot *pic);
void CopyGlibEntry(struct PictureSlot *src, int16_t frame, int16_t by_id, struct PictureSlot *dst,
                   int16_t dst_frame);
void ClearPictureSlots(void);
void FillHalfCellRect(int16_t row, int16_t column, int16_t height, int16_t width, int16_t colour);
void SaveScreenArea(int16_t y, int16_t x, int16_t height, int16_t width);
void RestoreScreenArea(int16_t y, int16_t x, int16_t height, int16_t width);
void BackdropHookNop(void);
void ScreenTextStub(void);
void ViewHookNop1(void);
void ViewHookNop2(void);
int8_t LastInputAccepted(void);
void InitMessageWindow(void);
void PrintAt(int16_t column, int16_t row, int16_t colour, int16_t background, char *format, ...);
void PrintCharAt(int16_t column, int16_t row, int16_t colour, int16_t background, int16_t count, int16_t ch);
extern __far char FmtPrintChar[];          /* $2CDBC: not code, the format "%c" (assembler) */
int8_t IsPunctuation(int16_t ch);

#endif

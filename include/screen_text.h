/* screen_text.h - module m2c418 ($2C418-$2CDE2): pictures and text on the
 * screen.  Hand-written interface of src/screen_text.c.
 * struct PictureSlot: include/pod_shared.h. */
#ifndef POD_SCREEN_TEXT_H
#define POD_SCREEN_TEXT_H

/* text cells of the screen */
#define TEXT_COLUMNS     40
#define TEXT_ROWS        25

/* text rows */
#define MESSAGE_ROW      0x17
#define STATUS_ROW       0x18
#define BACKGROUND_LOW   6      /* grey: background of the rows from MESSAGE_ROW,
                                   paper of the message window and of the buttons */

/* text colours: pens of the game palette (entry 0 of ALWAYS.TLB; UpdateScreen
 * keeps pens 4-18 of it and takes 1-3 and 19-31 from the picture shown).
 * With a background: COLOUR_PAIR(pen, background), ink | paper << 4. */
#define COLOUR_BLACK     0      /* ink on a white paper */
#define COLOUR_WARNING   4      /* red: errors, warnings and questions; hit points
                                   below the maximum, characters out of the fight;
                                   the hot key letter of the underlined gadgets */
#define COLOUR_LIGHT_MAGENTA 7  /* page, word number and hint of the journal question */
#define COLOUR_DARK_CYAN 8      /* label of a pressed button; disabled label on a
                                   yellow gadget */
#define COLOUR_YELLOW    9      /* names of the enemies in combat, the answer to the
                                   journal question, the mourners of an old age death */
#define COLOUR_NORMAL    10     /* light cyan: the usual text */
#define COLOUR_LIGHT_GREEN 11   /* the loading message at start, the labels of the
                                   journal question */
#define COLOUR_MAGENTA   13     /* names of the characters who can train
                                   (Player.can_advance_level) */
#define COLOUR_DISABLED  14     /* dark grey: labels of disabled buttons and gadgets */
#define COLOUR_WHITE     0x0f   /* highlighted text, headers, selected lines, the hot
                                   key letter of the buttons */
#define COLOUR_PAIR(ink, paper)  ((uint8_t)(ink) + (uint8_t)(paper) * 16)
#define COLOUR_BLACK_ON_WHITE COLOUR_PAIR(COLOUR_BLACK, COLOUR_WHITE)  /* the error line,
                                   gadgets with colour 0 */

/* an entry of a picture glib: its 32-colour palette after 8 bytes */
struct GlibPaletteEntry {
    uint8_t header[8];                  /* not read here */
    uint8_t colours[0x60];              /* R G B of colours 0..31 */
};

/* one plane of the screen area saved by SaveScreenArea (SavedScreenArea,
 * $74A48) */
struct SavedPlane {
    uint8_t bytes[0x90];
};

int8_t PictureFrameCount(struct PictureSlot *pic);
void DrawFrameHiddenAtCell(int16_t x, int16_t y, int16_t frame, int16_t unused,
                           struct PictureSlot *pic);
void DrawFrameHiddenAt(int16_t x, int16_t y, int16_t frame, int16_t unused,
                       struct PictureSlot *pic);
void DrawFrameAt(int16_t x, int16_t y, int16_t frame, int16_t unused, struct PictureSlot *pic);
void MirrorPictureFrame(struct PictureSlot *pic, int16_t frame);
void DrawPictureAtCell(int16_t column, int16_t row, struct PictureSlot *pic);
void DrawPictureFrameAtCell(int16_t column, int16_t row, int16_t frame, struct PictureSlot *pic);
void FindPictureFrameId(struct PictureSlot *pic, int16_t id);
void DrawOnHiddenScreen(int16_t copy_visible);
void SetDrawMode(int16_t mode);
void SetCurrentPicture(struct PictureSlot *pic);
void UpdateScreen(void);
void FadeToPicturePalette(struct PictureSlot *pic);
void SetPicturePalette(int16_t fade, struct PictureSlot *pic);
void TranslatePictureColours(uint8_t *table, int16_t frame, struct PictureSlot *pic);
void CopyGlibEntry(struct PictureSlot *src, int16_t frame, int16_t by_id, struct PictureSlot *dst,
                   int16_t dst_frame);
void ClearPictureSlots(void);
void FillHalfCellRect(int16_t column, int16_t row, int16_t width, int16_t height, int16_t colour);
void SaveScreenArea(int16_t y, int16_t x, int16_t height, int16_t width);
void RestoreScreenArea(int16_t y, int16_t x, int16_t height, int16_t width);
void BackdropHookNop(void);
void ScreenTextStub(void);
void ViewHookNop1(void);
void ViewHookNop2(void);
int8_t LastInputAccepted(void);
void InitMessageWindow(void);
void PrintAt(int16_t column, int16_t row, int16_t colour, int16_t background, char *format, ...);
void PrintCharAt(int16_t column, int16_t row, int16_t colour, int16_t background, int16_t count,
                 int16_t ch);
extern __far char FmtPrintChar[];          /* $2CDBC: not code, the format "%c" (assembler) */
int8_t IsPunctuation(int16_t ch);

#endif

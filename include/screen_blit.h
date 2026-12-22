/* screen_blit.h - module m52f3e ($52F3E-$54416): the double buffered
 * display, font, rectangles, scrolling, palette, drawing position, plane
 * blocks, run-length images, the timer.  Hand-written interface of
 * src/screen_blit.c. */
#ifndef POD_SCREEN_BLIT_H
#define POD_SCREEN_BLIT_H

/* the masks of one plane for the text colour (GlyphMasks[4], set by
 * ColourPlaneMasks): a pixel becomes (glyph & and_mask) ^ xor_mask */
struct GlyphMasks {
    uint16_t xor_mask;          /* $FFFF inverts, 0 keeps */
    uint16_t and_mask;          /* $FFFF: the glyph shows; 0: a solid plane (xor_mask) */
};

void ResumeDisplay(void);
void CloseDisplay(void);
void SuspendDisplay(void);
void SwapScreensAlias(void);
void SwapScreens(void);
void ShowFrontScreen(void);
void CopyVisibleToHidden(void);
void SwapAndCopyScreen(void);
void MergeScreenPlanes(void);
void SelectDrawBuffer(int16_t on_visible);
int8_t DrawingOnVisible(void);
int32_t ReadFontFile(int16_t file);
void LoadFontFile(int16_t disk, char *name);
void ColourPlaneMasks(uint16_t *and_mask, uint16_t *xor_mask, int16_t colour, int16_t plane_bit);
int16_t PlotPixel(int16_t row, int16_t column, int16_t ch, int16_t colour);
void FillRect(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t pen);
void SetPen(int16_t pen);
void DrawRect(int16_t top, int16_t left, int16_t bottom, int16_t right);
void SetWriteMaskAll(void);
void ScrollScreenRows(int16_t top, int16_t bottom, int16_t dy, int16_t fill);
void ScrollArea(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t to_row,
                int16_t to_column, int16_t fill);
void BlitScreenBox(int16_t top, int16_t left, int16_t bottom, int16_t right);
void LoadPalette(int16_t extra);
void SetPaletteColour(int16_t index, int16_t rgb);
void ConvertPalette(uint8_t *rgb);
void SetPalette(uint8_t *rgb);
void SetPaletteSwap(uint8_t *rgb);
void PaletteHookNop(void);
int16_t ScreenHeight(void);
int16_t ScreenWidth(void);
int16_t PixelByteShift(void);
int16_t PlaneCount(void);
int8_t Is256ColourDisplay(void);
void SelectPlane(int16_t plane);
void SetDrawPos(int16_t row, int16_t column);
void *DrawPosAddr(void);
void GetScreenBlock(void *dest, int16_t rows, int16_t bytes);
void PutScreenBlock(void *src, int16_t rows, int16_t bytes, int16_t skip);
void DrawPackedImage(uint8_t *image, int16_t plane_size, int16_t rows, int16_t bytes, int16_t skip,
                     int16_t planes);
void PutMaskedBlock(uint8_t *src, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip);
void BlitHookNop(void);
void UnpackRleClipped(int16_t skip_rows, int16_t rows, int16_t skip_columns, int16_t width,
                      uint8_t *ctrl, uint8_t *data);
void OpenTimer(void);

#endif

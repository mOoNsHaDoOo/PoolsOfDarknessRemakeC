/* screen_blit.h - module m52f3e ($52F3E-$54416): the double buffered
 * display, font, rectangles, scrolling, palette, drawing position, plane
 * blocks, run-length images, the timer.  Hand-written interface of
 * src/screen_blit.c. */
#ifndef POD_SCREEN_BLIT_H
#define POD_SCREEN_BLIT_H

struct GlyphMasks {
    uint16_t xor_mask;
    uint16_t and_mask;
};

void ResumeDisplay(void);
void CloseDisplay(void);
void SuspendDisplay(void);
void SwapScreensEntry2(void);
void SwapScreens(void);
void ShowFrontScreen(void);
void CopyHiddenScreen(void);
void SwapAndCopyScreen(void);
void MergeScreenPlanes(void);
void SelectDrawBuffer(int16_t hidden);
int8_t DrawingHidden(void);
int32_t ReadPaletteFile(int16_t file);
void LoadPaletteFile(int16_t disk, char *name);
void ColourPlaneMasks(uint16_t *and_mask, uint16_t *xor_mask, int16_t colour, int16_t plane_bit);
int16_t PlotPixel(int16_t row, int16_t column, int16_t ch, int16_t colour);
void FillRect(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t pen);
void SetPen(int16_t pen);
void DrawRect(int16_t top, int16_t left, int16_t bottom, int16_t right);
void SetWriteMaskAll(void);
void ScrollScreenRows(int16_t top, int16_t bottom, int16_t dy, int16_t fill);
void ScrollArea(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t to_row, int16_t to_column,
                int16_t fill);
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
int8_t PaletteLockedStub(void);
void SelectPlane(int16_t plane);
void SetDrawPos(int16_t row, int16_t column);
uint8_t *DrawPosAddr(void);
void GetScreenBlock(uint16_t *dest, int16_t rows, int16_t bytes);
void PutScreenBlock(uint8_t *src, int16_t rows, int16_t bytes, int16_t skip);
void DrawPackedImage(uint8_t *image, int16_t p2, int16_t p3, int16_t bytes, int16_t p5, int16_t planes);
void PutMaskedBlock(uint8_t *src, uint8_t *mask, int16_t rows, int16_t bytes, int16_t skip);
void BlitHookNop(void);
void UnpackRleClipped(int16_t skip_rows, int16_t rows, int16_t skip_columns, int16_t width, uint8_t *ctrl,
                      uint8_t *data);
void OpenTimer(void);

#endif

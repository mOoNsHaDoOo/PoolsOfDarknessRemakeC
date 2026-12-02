/* open_display.c - module m52d34 ($52D34-$52F3E) of the original program.
 *
 * Opening the display: two custom screens of 320x200 (4 bitplanes, or 5
 * in 32 colour mode), each with a borderless window for the input, used
 * as a double buffer.  The bitplane addresses of both screens are kept in
 * ScreenPlanes for the drawing routines (src/screen_blit.c).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define SCREEN_ROW_WORDS    20      /* 320 pixels */

extern uint8_t Colours32;                         /* $738E2 32 colour mode */
extern struct ScreenSetup ScreenSetups[2];         /* the two screens */
extern uint16_t BlackPalette[32];                     /* an all-black palette */
extern uint16_t Palette[32];                       /* $7398C */
extern struct DisplayScreen *GameScreen[2];     /* $77F06 the two screens */
extern uint8_t *ScreenPlanes[2][SCREEN_PLANES_MAX]; /* $77F0E their bitplanes */
extern void *ScreenWindow0;                     /* $77F36 */
extern void *ScreenWindow1;                     /* $77F3E */
extern uint16_t ScreenRowWords;                    /* $77F3A */
extern uint8_t NarrowRows;                         /* set when the display is open */
extern uint8_t DrawHiddenFlag;                    /* $755B2 */
extern uint8_t VisibleScreen;                     /* $755B1 */
extern uint8_t DrawBufferIndex;                   /* $755B0 */
extern uint8_t DisplaySuspended;                  /* $738D8 */

extern __far char GraphicsLibName[];            /* $52F1A */
extern __far char IntuitionLibName[];           /* $52F2B */

/*
 * SetColourMode   [$52d34]
 * Bit 0 of mode: the display will use 32 colours.
 */
void SetColourMode(int16_t mode)
{
    if (mode & 1)
        Colours32 = 1;
}

/* the colour count of LoadRGB4 */
#define COLOUR_COUNT  (Colours32 ? 32L : 16L)

/* opens screen n of the double buffer, keeps its planes and shows the
 * title bar no more; black colours while it is drawn */
static void open_game_screen(int16_t n)
{
    GameScreen[n] = (struct DisplayScreen *)OpenScreen((int32_t)&ScreenSetups[n].new_screen);
    ScreenPlanes[n][0] = GameScreen[n]->bitmap.planes[0];
    ScreenPlanes[n][1] = GameScreen[n]->bitmap.planes[1];
    ScreenPlanes[n][2] = GameScreen[n]->bitmap.planes[2];
    ScreenPlanes[n][3] = GameScreen[n]->bitmap.planes[3];
    if (Colours32)
        ScreenPlanes[n][4] = GameScreen[n]->bitmap.planes[4];
    ShowTitle((int32_t)GameScreen[n], 0);
    LoadRGB4((int32_t)&GameScreen[n]->viewport, (int32_t)BlackPalette, COLOUR_COUNT);
    ScreenSetups[n].new_window.screen = GameScreen[n];
}

/*
 * OpenDisplay   [$52d44]
 * Opens the libraries, both screens with their windows, clears them and
 * shows the first one with the game palette.
 */
void OpenDisplay(void)
{
    GfxBase = (void *)OpenLibrary((int32_t)GraphicsLibName, 0);
    IntuitionBase = (void *)OpenLibrary((int32_t)IntuitionLibName, 0);
    if (Colours32) {
        ScreenSetups[0].new_screen.depth = 5;
        ScreenSetups[1].new_screen.depth = 5;
    }
    open_game_screen(0);
    ScreenWindow0 = (void *)OpenWindow((int32_t)&ScreenSetups[0].new_window);
    ClearMenuStrip((int32_t)ScreenWindow0);
    ScreenRowWords = SCREEN_ROW_WORDS;
    NarrowRows = 1;
    DrawHiddenFlag = 1;
    VisibleScreen = 0;
    DrawBufferIndex = 0;
    FillScreenColour(0);
    LoadRGB4((int32_t)&GameScreen[0]->viewport, (int32_t)Palette, COLOUR_COUNT);

    open_game_screen(1);
    ScreenWindow1 = (void *)OpenWindow((int32_t)&ScreenSetups[1].new_window);
    ClearMenuStrip((int32_t)ScreenWindow1);
    SelectDrawBuffer(0);
    FillScreenColour(0);
    SelectDrawBuffer(1);
    LoadRGB4((int32_t)&GameScreen[1]->viewport, (int32_t)Palette, COLOUR_COUNT);
    ScreenToFront((int32_t)GameScreen[0]);
    DisplaySuspended = 0;
}

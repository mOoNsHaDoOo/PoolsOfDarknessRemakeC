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
#include "pod_vars.h"

#define SCREEN_ROW_WORDS    20      /* 320 pixels */

extern struct ScreenSetup ScreenSetups[2];         /* the two screens */
extern uint16_t BlackPalette[32];                     /* an all-black palette */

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

/* opens the screen `screen' of the double buffer, keeps its planes and shows the
 * title bar no more; black colours while it is drawn */
static void open_game_screen(int16_t screen)
{
    GameScreen[screen] = OpenScreen(&ScreenSetups[screen].new_screen);
    ScreenPlanes[screen][0] = GameScreen[screen]->bitmap.planes[0];
    ScreenPlanes[screen][1] = GameScreen[screen]->bitmap.planes[1];
    ScreenPlanes[screen][2] = GameScreen[screen]->bitmap.planes[2];
    ScreenPlanes[screen][3] = GameScreen[screen]->bitmap.planes[3];
    if (Colours32)
        ScreenPlanes[screen][4] = GameScreen[screen]->bitmap.planes[4];
    ShowTitle(GameScreen[screen], 0);
    LoadRGB4(&GameScreen[screen]->viewport, BlackPalette, COLOUR_COUNT);
    ScreenSetups[screen].new_window.screen = GameScreen[screen];
}

/*
 * OpenDisplay   [$52d44]
 * Opens the libraries, both screens with their windows, clears them and
 * shows the first one with the game palette; the drawing goes to the
 * visible screen.
 */
void OpenDisplay(void)
{
    GfxBase = OpenLibrary(GraphicsLibName, 0);
    IntuitionBase = OpenLibrary(IntuitionLibName, 0);
    if (Colours32) {
        ScreenSetups[0].new_screen.depth = SCREEN_PLANES_MAX;
        ScreenSetups[1].new_screen.depth = SCREEN_PLANES_MAX;
    }
    open_game_screen(0);
    ScreenWindow0 = OpenWindow(&ScreenSetups[0].new_window);
    ClearMenuStrip(ScreenWindow0);
    ScreenRowWords = SCREEN_ROW_WORDS;
    NarrowRows = 1;
    DrawOnVisibleFlag = 1;              /* drawing on screen 0, in front */
    VisibleScreen = 0;
    DrawBufferIndex = 0;
    FillScreenColour(0);
    LoadRGB4(&GameScreen[0]->viewport, Palette, COLOUR_COUNT);

    open_game_screen(1);
    ScreenWindow1 = OpenWindow(&ScreenSetups[1].new_window);
    ClearMenuStrip(ScreenWindow1);
    SelectDrawBuffer(0);                /* clears the hidden screen 1 */
    FillScreenColour(0);
    SelectDrawBuffer(1);                /* back to the visible screen 0 */
    LoadRGB4(&GameScreen[1]->viewport, Palette, COLOUR_COUNT);
    ScreenToFront(GameScreen[0]);
    DisplaySuspended = 0;
}

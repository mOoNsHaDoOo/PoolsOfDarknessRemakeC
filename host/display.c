/* display.c - graphics.library and intuition.library on the host: the
 * screens of the game (docs/PORTING.md).
 *
 * The game draws by itself into the bitplanes of its two screens
 * (src/screen_blit.c); OpenScreen gives it a struct DisplayScreen
 * (open_display.h) with planes allocated in the memory of the game and
 * opens the SDL window.  Phase 1: nothing is shown yet; LoadRGB4 keeps the
 * palette.  Phase 2 converts the planes of the visible screen into the
 * window with that palette at every frame.
 */
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

#define WINDOW_SCALE  2
#define MAX_SCREENS   4

/* a screen of the game, then what the host keeps of it */
struct HostScreen {
    struct DisplayScreen screen;        /* what the game reads */
    int width, height, depth;
    uint16_t palette[32];               /* LoadRGB4: $0RGB */
};

static struct HostScreen *screens[MAX_SCREENS];
static SDL_Window *window;
static int sdl_video;

void HostDisplayInit(void)
{
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        HOST_TRACE("SDL video: %s", SDL_GetError());
        return;
    }
    sdl_video = 1;
}

void HostDisplayQuit(void)
{
    if (window != NULL)
        SDL_DestroyWindow(window);
    window = NULL;
    if (sdl_video)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    sdl_video = 0;
}

static struct HostScreen *screen_of_viewport(void *viewport)
{
    int i;

    for (i = 0; i < MAX_SCREENS; i++)
        if (screens[i] != NULL && (void *)&screens[i]->screen.viewport == viewport)
            return screens[i];
    return NULL;
}

void *OpenScreen(void *OSargs)
{
    struct NewScreenDef *ns = OSargs;
    struct HostScreen *s;
    struct BitMapData *bm;
    int i, row_bytes;

    for (i = 0; i < MAX_SCREENS && screens[i] != NULL; i++)
        ;
    if (i == MAX_SCREENS)
        return NULL;
    s = HostAlloc(sizeof(*s));
    s->width = ns->width;
    s->height = ns->height;
    s->depth = ns->depth;
    bm = &s->screen.bitmap;
    row_bytes = (s->width + 15) / 16 * 2;
    bm->bytes_per_row = (uint16_t)row_bytes;
    bm->rows = (uint16_t)s->height;
    bm->depth = (uint8_t)s->depth;
    for (i = 0; i < s->depth && i < 8; i++)
        bm->planes[i] = HostAlloc((size_t)row_bytes * (size_t)s->height);
    for (i = 0; i < MAX_SCREENS && screens[i] != NULL; i++)
        ;
    screens[i] = s;
    HOST_TRACE("OpenScreen(%dx%d, %d planes at %d,%d) = %p", s->width, s->height, s->depth,
               ns->left, ns->top, (void *)s);
    if (sdl_video && window == NULL) {
        window = SDL_CreateWindow("Pools of Darkness", SDL_WINDOWPOS_UNDEFINED,
                                  SDL_WINDOWPOS_UNDEFINED, s->width * WINDOW_SCALE,
                                  s->height * WINDOW_SCALE, 0);
        HOST_TRACE("SDL window: %s", window != NULL ? "open" : SDL_GetError());
    }
    if (getenv("POD_STOP_AT_SCREEN") != NULL) {
        HOST_TRACE("POD_STOP_AT_SCREEN: the first screen is open, the program ends");
        HostExitGame(0);
    }
    return s;
}

void CloseScreen(void *Screen)
{
    struct HostScreen *s = Screen;
    int i;

    HOST_TRACE("CloseScreen(%p)", Screen);
    if (s == NULL)
        return;
    for (i = 0; i < MAX_SCREENS; i++)
        if (screens[i] == s)
            screens[i] = NULL;
    for (i = 0; i < 8; i++)
        HostFree(s->screen.bitmap.planes[i]);
    HostFree(s);
}

void ShowTitle(void *Screen, int32_t ShowIt)
{
    HOST_TRACE("ShowTitle(%p, %ld)", Screen, (long)ShowIt);
}

void ScreenToFront(void *Screen)
{
    HOST_TRACE("ScreenToFront(%p)", Screen);
}

void *OpenWindow(void *OWargs)
{
    void *w = HostAlloc(0x100);

    HOST_TRACE("OpenWindow(%p) = %p", OWargs, w);
    return w;
}

void CloseWindow(void *Window)
{
    HOST_TRACE("CloseWindow(%p)", Window);
    HostFree(Window);
}

void ClearMenuStrip(void *Window)
{
    HOST_TRACE("ClearMenuStrip(%p)", Window);
}

void SetPointer(void *Window, void *Pointer, int32_t Height, int32_t Width, int32_t Xoffset,
                int32_t Yoffset)
{
    HOST_TRACE("SetPointer(%p, %p, %ld, %ld, %ld, %ld)", Window, Pointer, (long)Height,
               (long)Width, (long)Xoffset, (long)Yoffset);
}

void ClearPointer(void *Window)
{
    HOST_TRACE("ClearPointer(%p)", Window);
}

/* the colours are $0RGB words (native order: the data of the game is
 * converted by tools/gen_hostdata.py; phase 3: the palettes read from files) */
void LoadRGB4(void *viewPort, void *colors, int32_t count)
{
    struct HostScreen *s = screen_of_viewport(viewPort);

    HOST_TRACE("LoadRGB4(%p, %p, %ld)", viewPort, colors, (long)count);
    if (s != NULL && count > 0)
        memcpy(s->palette, colors, (size_t)(count > 32 ? 32 : count) * 2);
}

void SetAPen(void *rastPort, int32_t pen)
{
    HOST_TRACE("SetAPen(%p, %ld)", rastPort, (long)pen);
}

void SetBPen(void *rastPort, int32_t pen)
{
    HOST_TRACE("SetBPen(%p, %ld)", rastPort, (long)pen);
}

void SetDrMd(void *rastPort, int32_t drawMode)
{
    HOST_TRACE("SetDrMd(%p, %ld)", rastPort, (long)drawMode);
}

void RectFill(void *rastPort, int32_t xl, int32_t yl, int32_t xu, int32_t yu)
{
    HOST_TRACE("RectFill(%p, %ld, %ld, %ld, %ld): not drawn (phase 2)", rastPort, (long)xl,
               (long)yl, (long)xu, (long)yu);
}

void ScrollRaster(void *rastPort, int32_t dX, int32_t dY, int32_t minx, int32_t miny,
                  int32_t maxx, int32_t maxy)
{
    HOST_TRACE("ScrollRaster(%p, %ld, %ld, %ld, %ld, %ld, %ld): not drawn (phase 2)", rastPort,
               (long)dX, (long)dY, (long)minx, (long)miny, (long)maxx, (long)maxy);
}

/* the game drives the blitter itself (blitter.c): its registers are the
 * fake ones of host/custom.c, the blit is not done yet (phase 2) */
void WaitBlit(void) { }
void OwnBlitter(void) { }
void DisownBlitter(void) { }

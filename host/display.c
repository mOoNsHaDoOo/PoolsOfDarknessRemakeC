/* display.c - graphics.library and intuition.library on the host: the
 * screens of the game (docs/PORTING.md).
 *
 * The game draws by itself into the bitplanes of its two screens
 * (src/screen_blit.c) and with the blitter (src/blitter.c, emulated in
 * host/custom.c).  OpenScreen gives it a struct DisplayScreen
 * (open_display.h) laid out as the struct Screen of AmigaOS, with real
 * bitplanes in the low memory of the game, the ViewPort, RastPort and
 * BitMap filled in as far as the game and these functions use them.
 *
 * The planes hold the bytes of the Amiga (leftmost pixel in bit 7), the
 * colours are the $0RGB words of LoadRGB4.  HostDisplayPresent turns the
 * screen in front (the last opened or brought to front) into the SDL
 * window, WINDOW_SCALE times bigger; the vertical blank of the host calls
 * it 50 times a second, and ScreenToFront when a screen comes to the front.
 *
 * POD_SCREENSHOT=file.bmp: the last frame (320x200, one pixel per pixel
 * of the Amiga) is saved at the end of the program, also when it stops
 * at POD_STOP_AT_SCREEN; it works with SDL_VIDEODRIVER=dummy.
 * POD_SHOTS=dir:ms (phase 5): the frame is saved every ms milliseconds as
 * dir/shot_NNNNNNN.bmp (NNNNNNN: the milliseconds since the start), only
 * when it differs from the last one saved.  POD_KEYS "shot:NAME" saves the
 * frame on the screen at that moment as NAME.bmp in dir (or in the folder
 * of POD_SHOTDIR, else the current one).
 * POD_TEST_DISPLAY=1: see host/display_test.c.
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

#define WINDOW_SCALE  3
#define MAX_SCREENS   4

/* struct RastPort of AmigaOS: the fields after Mask (+$18) that the host
 * keeps, as offsets into RastPortData.pens_and_more */
#define RP_FG_PEN     (0x19 - 0x19)
#define RP_BG_PEN     (0x1a - 0x19)
#define RP_DRAW_MODE  (0x1c - 0x19)
#define JAM2          1
#define COMPLEMENT    2

/* the first colour of the sprites: the pointer is sprite 0, colours 17-19 */
#define POINTER_COLOUR  17
#define POINTER_LINES   64

/* a screen of the game, then what the host keeps of it */
struct HostScreen {
    struct DisplayScreen screen;        /* what the game reads */
    int width, height, depth;
    uint16_t palette[32];               /* LoadRGB4: $0RGB */
};

static struct HostScreen *screens[MAX_SCREENS];
static struct HostScreen *front;        /* the screen shown */
static SDL_Window *window;
static SDL_Surface *frame;              /* the last frame, 1:1 */
static int sdl_video;

/* the pointer as the game last set it (SetPointer) */
static struct {
    int set, height, width, x_offset, y_offset;
    uint16_t lines[POINTER_LINES][2];
    uint16_t colours[3];                /* the colours it was made with */
    SDL_Cursor *cursor;
} pointer;

static void save_screenshot(void);
static void periodic_shot(void);
static void note_change(void);

void HostDisplayInit(void)
{
    HostCustomInit();
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        HOST_TRACE("SDL video: %s", SDL_GetError());
        return;
    }
    sdl_video = 1;
}

void HostDisplayQuit(void)
{
    save_screenshot();
    HostCustomQuit();
    if (pointer.cursor != NULL)
        SDL_FreeCursor(pointer.cursor);
    pointer.cursor = NULL;
    if (frame != NULL)
        SDL_FreeSurface(frame);
    frame = NULL;
    if (window != NULL)
        SDL_DestroyWindow(window);
    window = NULL;
    if (sdl_video)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    sdl_video = 0;
}

static uint32_t rgb4_to_argb(uint16_t rgb4)
{
    return 0xff000000u | (uint32_t)((rgb4 >> 8) & 0xf) * 0x110000u
           | (uint32_t)((rgb4 >> 4) & 0xf) * 0x1100u | (uint32_t)(rgb4 & 0xf) * 0x11u;
}

/* the colour index of pixel (x, y) of a screen */
static int pixel_of(const struct HostScreen *s, int x, int y)
{
    const struct BitMapData *bm = &s->screen.bitmap;
    size_t offset = (size_t)y * bm->bytes_per_row + (size_t)(x >> 3);
    int bit = 7 - (x & 7), colour = 0, p;

    for (p = 0; p < s->depth; p++)
        colour |= ((bm->planes[p][offset] >> bit) & 1) << p;
    return colour;
}

static void set_pixel(struct HostScreen *s, int x, int y, int colour, int planes)
{
    struct BitMapData *bm = &s->screen.bitmap;
    size_t offset = (size_t)y * bm->bytes_per_row + (size_t)(x >> 3);
    uint8_t bit = (uint8_t)(0x80 >> (x & 7));
    int p;

    for (p = 0; p < s->depth; p++) {
        if (!(planes & (1 << p)))
            continue;
        if (colour & (1 << p))
            bm->planes[p][offset] |= bit;
        else
            bm->planes[p][offset] &= (uint8_t)~bit;
    }
}

/* the front screen into `frame' (made on first use, also with no window) */
static void build_frame(void)
{
    uint32_t argb[32];
    int x, y, i;

    if (front == NULL)
        return;
    if (frame != NULL && (frame->w != front->width || frame->h != front->height)) {
        SDL_FreeSurface(frame);
        frame = NULL;
    }
    if (frame == NULL) {
        frame = SDL_CreateRGBSurfaceWithFormat(0, front->width, front->height, 32,
                                               SDL_PIXELFORMAT_ARGB8888);
        if (frame == NULL)
            return;
    }
    for (i = 0; i < 32; i++)
        argb[i] = rgb4_to_argb(front->palette[i]);
    SDL_LockSurface(frame);
    for (y = 0; y < front->height; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)frame->pixels + (size_t)y * frame->pitch);

        for (x = 0; x < front->width; x++)
            row[x] = argb[pixel_of(front, x, y)];
    }
    SDL_UnlockSurface(frame);
}

/* redraws the window from the bitmap of the screen in front */
void HostDisplayPresent(void)
{
    SDL_Surface *target;

    HostBlitterRun();                   /* a blit the game left running */
    build_frame();
    note_change();
    periodic_shot();
    if (window == NULL || frame == NULL)
        return;
    target = SDL_GetWindowSurface(window);
    if (target == NULL)
        return;
    SDL_BlitScaled(frame, NULL, target, NULL);
    SDL_UpdateWindowSurface(window);
}

/* ---- shots (phase 5) */

static struct {
    int init;
    char dir[512];
    uint32_t interval_ms;               /* POD_SHOTS: 0 = no periodic shots */
    uint64_t next_us;
    uint32_t *last;                     /* the last periodic frame saved */
    size_t last_size;
} shots;

static void shots_init(void)
{
    const char *env = getenv("POD_SHOTS");
    const char *colon;
    size_t n;

    shots.init = 1;
    if (env != NULL && *env != '\0') {
        colon = strrchr(env, ':');
        /* (only digits after it: the colon of a Windows drive is the path's) */
        if (colon != NULL && strspn(colon + 1, "0123456789") != strlen(colon + 1))
            colon = NULL;
        n = colon != NULL ? (size_t)(colon - env) : strlen(env);
        if (n >= sizeof(shots.dir))
            n = sizeof(shots.dir) - 1;
        memcpy(shots.dir, env, n);
        shots.dir[n] = '\0';
        shots.interval_ms = colon != NULL ? (uint32_t)strtoul(colon + 1, NULL, 10) : 1000;
        return;
    }
    env = getenv("POD_SHOTDIR");
    if (env != NULL && strlen(env) < sizeof(shots.dir))
        strcpy(shots.dir, env);
}

static void save_frame_as(const char *name)
{
    char path[1024];

    build_frame();
    if (frame == NULL) {
        HOST_TRACE("shot %s: no screen to save", name);
        return;
    }
    if (shots.dir[0] != '\0' && name[0] != '/')
        snprintf(path, sizeof(path), "%s/%s.bmp", shots.dir, name);
    else
        snprintf(path, sizeof(path), "%s.bmp", name);
    if (SDL_SaveBMP(frame, path) != 0)
        HOST_TRACE("shot %s: %s", path, SDL_GetError());
    else
        HOST_TRACE("shot: frame saved in %s", path);
}

void HostDisplaySaveShot(const char *name)
{
    if (!shots.init)
        shots_init();
    save_frame_as(name);
}

/* when the frame last changed (POD_KEYS "ws"): kept at every vertical blank */
static struct {
    uint32_t *pixels;
    size_t size;
    uint64_t changed_us;
} still;

static void note_change(void)
{
    size_t size;

    if (frame == NULL)
        return;
    size = (size_t)frame->h * (size_t)frame->pitch;
    if (still.pixels != NULL && still.size == size && memcmp(still.pixels, frame->pixels, size) == 0)
        return;
    if (still.size != size) {
        free(still.pixels);
        still.pixels = malloc(size);
        still.size = still.pixels != NULL ? size : 0;
    }
    if (still.pixels != NULL)
        memcpy(still.pixels, frame->pixels, size);
    still.changed_us = HostMicros();
}

uint64_t HostDisplayStillMicros(void)
{
    return HostMicros() - still.changed_us;
}

/* POD_SHOTS: at a vertical blank, the frame if it is time and it changed */
static void periodic_shot(void)
{
    char name[32];
    uint64_t now;
    size_t size;

    if (!shots.init)
        shots_init();
    if (shots.interval_ms == 0 || frame == NULL)
        return;
    now = HostMicros();
    if (now < shots.next_us)
        return;
    shots.next_us = now + (uint64_t)shots.interval_ms * 1000;
    size = (size_t)frame->h * (size_t)frame->pitch;
    if (shots.last != NULL && shots.last_size == size
        && memcmp(shots.last, frame->pixels, size) == 0)
        return;
    free(shots.last);
    shots.last = malloc(size);
    shots.last_size = shots.last != NULL ? size : 0;
    if (shots.last != NULL)
        memcpy(shots.last, frame->pixels, size);
    snprintf(name, sizeof(name), "shot_%07lu", (unsigned long)(now / 1000));
    save_frame_as(name);
}

static void save_screenshot(void)
{
    const char *file = getenv("POD_SCREENSHOT");

    if (file == NULL || *file == '\0')
        return;
    build_frame();
    if (frame == NULL) {
        HOST_TRACE("POD_SCREENSHOT: no screen to save");
        return;
    }
    if (SDL_SaveBMP(frame, file) != 0)
        HOST_TRACE("POD_SCREENSHOT %s: %s", file, SDL_GetError());
    else
        HOST_TRACE("POD_SCREENSHOT: frame saved in %s", file);
}

static struct HostScreen *screen_of_viewport(void *viewport)
{
    int i;

    for (i = 0; i < MAX_SCREENS; i++)
        if (screens[i] != NULL && (void *)&screens[i]->screen.viewport == viewport)
            return screens[i];
    return NULL;
}

static struct HostScreen *screen_of_rastport(void *rastport)
{
    int i;

    for (i = 0; i < MAX_SCREENS; i++)
        if (screens[i] != NULL && (void *)&screens[i]->screen.rastport == rastport)
            return screens[i];
    return NULL;
}

static void put_word(uint8_t *at, int value)
{
    int16_t w = (int16_t)value;

    memcpy(at, &w, 2);
}

void *OpenScreen(void *OSargs)
{
    struct NewScreenDef *ns = OSargs;
    struct HostScreen *s;
    struct BitMapData *bm;
    struct RastPortData *rp;
    uint32_t bitmap_address;
    int i, row_bytes;

    for (i = 0; i < MAX_SCREENS && screens[i] != NULL; i++)
        ;
    if (i == MAX_SCREENS)
        return NULL;
    s = HostAlloc(sizeof(*s));
    s->width = ns->width;
    s->height = ns->height;
    s->depth = ns->depth < 1 ? 1 : ns->depth > 8 ? 8 : ns->depth;
    /* struct Screen: LeftEdge, TopEdge, Width, Height (native words) */
    put_word(&s->screen.head[0x08], ns->left);
    put_word(&s->screen.head[0x0a], ns->top);
    put_word(&s->screen.head[0x0c], s->width);
    put_word(&s->screen.head[0x0e], s->height);
    bm = &s->screen.bitmap;
    row_bytes = (s->width + 15) / 16 * 2;
    bm->bytes_per_row = (uint16_t)row_bytes;
    bm->rows = (uint16_t)s->height;
    bm->depth = (uint8_t)s->depth;
    for (i = 0; i < s->depth; i++)
        bm->planes[i] = HostAlloc((size_t)row_bytes * (size_t)s->height);
    /* the RastPort: its BitMap (a 32-bit address, the memory is low), all
     * planes written, pen 1 on 0, JAM2 as InitRastPort leaves them */
    rp = &s->screen.rastport;
    bitmap_address = ADDR_TO_ULONG(bm);
    memcpy(&rp->layer_to_gels[4], &bitmap_address, 4);
    rp->mask = 0xff;
    rp->pens_and_more[RP_FG_PEN] = 1;
    rp->pens_and_more[RP_BG_PEN] = 0;
    rp->pens_and_more[RP_DRAW_MODE] = JAM2;
    for (i = 0; i < MAX_SCREENS && screens[i] != NULL; i++)
        ;
    screens[i] = s;
    front = s;                          /* a new screen opens in front */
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
    if (s == front)
        build_frame();                  /* the screenshot keeps the last picture */
    for (i = 0; i < MAX_SCREENS; i++)
        if (screens[i] == s)
            screens[i] = NULL;
    if (s == front) {
        front = NULL;
        for (i = MAX_SCREENS - 1; i >= 0 && front == NULL; i--)
            front = screens[i];
    }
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
    if (Screen != NULL)
        front = Screen;
    HostDisplayPresent();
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

/* ---- the mouse pointer: the sprite data of SetPointer as an SDL cursor */

/* the colours of the pointer: 17-19 of the screen in front, or those of
 * Intuition when the game has not loaded them */
static void pointer_colours(uint16_t colours[3])
{
    static const uint16_t intuition[3] = { 0xe44, 0x000, 0xeec };
    int i;

    for (i = 0; i < 3; i++)
        colours[i] = front != NULL ? front->palette[POINTER_COLOUR + i] : 0;
    if (colours[0] == 0 && colours[1] == 0 && colours[2] == 0)
        memcpy(colours, intuition, sizeof(intuition));
}

static void make_cursor(void)
{
    SDL_Surface *image;
    SDL_Cursor *cursor;
    uint32_t argb[4];
    int x, y, i, blank = 1;

    if (!sdl_video || !pointer.set)
        return;
    pointer_colours(pointer.colours);
    argb[0] = 0;                        /* transparent */
    for (i = 0; i < 3; i++)
        argb[i + 1] = rgb4_to_argb(pointer.colours[i]);
    image = SDL_CreateRGBSurfaceWithFormat(0, 16 * WINDOW_SCALE, pointer.height * WINDOW_SCALE,
                                           32, SDL_PIXELFORMAT_ARGB8888);
    if (image == NULL)
        return;
    SDL_LockSurface(image);
    for (y = 0; y < pointer.height * WINDOW_SCALE; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)image->pixels + (size_t)y * image->pitch);
        const uint16_t *line = pointer.lines[y / WINDOW_SCALE];

        for (x = 0; x < 16 * WINDOW_SCALE; x++) {
            int bit = 15 - x / WINDOW_SCALE;
            int colour = ((line[0] >> bit) & 1) | (((line[1] >> bit) & 1) << 1);

            row[x] = argb[colour];
            if (colour != 0)
                blank = 0;
        }
    }
    SDL_UnlockSurface(image);
    cursor = NULL;
    if (!blank) {
        int hot_x = -pointer.x_offset * WINDOW_SCALE, hot_y = -pointer.y_offset * WINDOW_SCALE;

        if (hot_x < 0 || hot_x >= image->w)
            hot_x = 0;
        if (hot_y < 0 || hot_y >= image->h)
            hot_y = 0;
        cursor = SDL_CreateColorCursor(image, hot_x, hot_y);
    }
    SDL_FreeSurface(image);
    if (blank) {
        SDL_ShowCursor(SDL_DISABLE);    /* the blank pointer: none */
    } else if (cursor != NULL) {
        SDL_SetCursor(cursor);
        SDL_ShowCursor(SDL_ENABLE);
    }
    if (pointer.cursor != NULL)
        SDL_FreeCursor(pointer.cursor);
    pointer.cursor = cursor;
}

/* Pointer: the sprite data (two control words, then two words a line, the
 * two planes; native words, as the game writes them) */
void SetPointer(void *Window, void *Pointer, int32_t Height, int32_t Width, int32_t Xoffset,
                int32_t Yoffset)
{
    const uint16_t *data = Pointer;
    int i;

    HOST_TRACE("SetPointer(%p, %p, %ld, %ld, %ld, %ld)", Window, Pointer, (long)Height,
               (long)Width, (long)Xoffset, (long)Yoffset);
    if (data == NULL || Height <= 0)
        return;
    if (Height > POINTER_LINES)
        Height = POINTER_LINES;
    pointer.set = 1;
    pointer.height = (int)Height;
    pointer.width = (int)Width;
    pointer.x_offset = (int)Xoffset;
    pointer.y_offset = (int)Yoffset;
    for (i = 0; i < Height; i++) {
        pointer.lines[i][0] = data[2 + 2 * i];
        pointer.lines[i][1] = data[3 + 2 * i];
    }
    make_cursor();
}

void ClearPointer(void *Window)
{
    HOST_TRACE("ClearPointer(%p)", Window);
    pointer.set = 0;
    if (!sdl_video)
        return;
    SDL_SetCursor(SDL_GetDefaultCursor());
    SDL_ShowCursor(SDL_ENABLE);
    if (pointer.cursor != NULL)
        SDL_FreeCursor(pointer.cursor);
    pointer.cursor = NULL;
}

/* the colours are $0RGB words (native order: the data of the game is
 * converted by tools/gen_hostdata.py; phase 3: the palettes read from files) */
void LoadRGB4(void *viewPort, void *colors, int32_t count)
{
    struct HostScreen *s = screen_of_viewport(viewPort);
    uint16_t now[3];

    HOST_TRACE("LoadRGB4(%p, %p, %ld)", viewPort, colors, (long)count);
    if (s == NULL || count <= 0)
        return;
    memcpy(s->palette, colors, (size_t)(count > 32 ? 32 : count) * 2);
    if (pointer.set && s == front) {    /* new pointer colours */
        pointer_colours(now);
        if (memcmp(now, pointer.colours, sizeof(now)) != 0)
            make_cursor();
    }
}

/* ---- drawing through a RastPort: only those of the screens */

void SetAPen(void *rastPort, int32_t pen)
{
    struct RastPortData *rp = rastPort;

    HOST_TRACE("SetAPen(%p, %ld)", rastPort, (long)pen);
    rp->pens_and_more[RP_FG_PEN] = (uint8_t)pen;
}

void SetBPen(void *rastPort, int32_t pen)
{
    struct RastPortData *rp = rastPort;

    HOST_TRACE("SetBPen(%p, %ld)", rastPort, (long)pen);
    rp->pens_and_more[RP_BG_PEN] = (uint8_t)pen;
}

void SetDrMd(void *rastPort, int32_t drawMode)
{
    struct RastPortData *rp = rastPort;

    HOST_TRACE("SetDrMd(%p, %ld)", rastPort, (long)drawMode);
    rp->pens_and_more[RP_DRAW_MODE] = (uint8_t)drawMode;
}

/* the rectangle clipped to the screen; 0 if nothing is left */
static int clip_rect(const struct HostScreen *s, int32_t *x0, int32_t *y0, int32_t *x1,
                     int32_t *y1)
{
    if (*x0 < 0)
        *x0 = 0;
    if (*y0 < 0)
        *y0 = 0;
    if (*x1 >= s->width)
        *x1 = s->width - 1;
    if (*y1 >= s->height)
        *y1 = s->height - 1;
    return *x0 <= *x1 && *y0 <= *y1;
}

/* RectFill: the pixels from (xl, yl) to (xu, yu), included, with the
 * foreground pen in the planes of the mask; COMPLEMENT inverts them */
void RectFill(void *rastPort, int32_t xl, int32_t yl, int32_t xu, int32_t yu)
{
    struct HostScreen *s = screen_of_rastport(rastPort);
    struct RastPortData *rp = rastPort;
    int x, y, mask, pen;

    HOST_TRACE("RectFill(%p, %ld, %ld, %ld, %ld)", rastPort, (long)xl, (long)yl, (long)xu,
               (long)yu);
    HostBlitterRun();
    if (s == NULL || !clip_rect(s, &xl, &yl, &xu, &yu))
        return;
    mask = rp->mask;
    pen = rp->pens_and_more[RP_FG_PEN];
    for (y = yl; y <= yu; y++)
        for (x = xl; x <= xu; x++) {
            if (rp->pens_and_more[RP_DRAW_MODE] & COMPLEMENT)
                set_pixel(s, x, y, ~pixel_of(s, x, y), mask);
            else
                set_pixel(s, x, y, pen, mask);
        }
}

/* ScrollRaster: the rectangle moves by (-dX, -dY); what it leaves free is
 * filled with the background pen */
void ScrollRaster(void *rastPort, int32_t dX, int32_t dY, int32_t minx, int32_t miny,
                  int32_t maxx, int32_t maxy)
{
    struct HostScreen *s = screen_of_rastport(rastPort);
    struct RastPortData *rp = rastPort;
    int x, y, w, h, fill, mask;
    uint8_t *copy;

    HOST_TRACE("ScrollRaster(%p, %ld, %ld, %ld, %ld, %ld, %ld)", rastPort, (long)dX, (long)dY,
               (long)minx, (long)miny, (long)maxx, (long)maxy);
    HostBlitterRun();
    if (s == NULL || !clip_rect(s, &minx, &miny, &maxx, &maxy))
        return;
    w = maxx - minx + 1;
    h = maxy - miny + 1;
    copy = malloc((size_t)w * (size_t)h);
    if (copy == NULL)
        return;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            copy[y * w + x] = (uint8_t)pixel_of(s, minx + x, miny + y);
    fill = rp->pens_and_more[RP_BG_PEN];
    mask = rp->mask;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            int from_x = x + dX, from_y = y + dY;
            int colour = from_x >= 0 && from_x < w && from_y >= 0 && from_y < h
                         ? copy[from_y * w + from_x] : fill;

            set_pixel(s, minx + x, miny + y, colour, mask);
        }
    free(copy);
}

/* the game drives the blitter itself (blitter.c) through the registers of
 * host/custom.c: a blit started by writing BLTSIZE is done here, before
 * the game can look at its result */
void WaitBlit(void)
{
    HostBlitterRun();
}

void OwnBlitter(void)
{
    HostBlitterRun();
}

void DisownBlitter(void)
{
    HostBlitterRun();
}

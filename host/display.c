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
 * screen in front (the last opened or brought to front) into a 320x200
 * frame and draws it in the SDL window; the vertical blank of the host
 * calls it 50 times a second, and ScreenToFront when a screen comes to the
 * front.
 *
 * The window (phase 7): resizable, the frame scaled without filtering
 * (nearest pixel) to the largest size that keeps its proportions, centred,
 * black bars around it.  POD_ASPECT=square (default: an Amiga pixel is a
 * square of the PC) or amiga (320x200 fills a 4:3 picture, as on an NTSC
 * monitor: the pixels are 1.2 times taller than wide); POD_INTEGER=1: only
 * whole multiples (with amiga, n x round(1.2 n) for each pixel); POD_SCALE=n:
 * the window n times the frame at the start (default: the largest whole
 * multiple that fits the desktop); POD_FULLSCREEN=1: full screen at the
 * start; F11 and Alt+Enter switch between window and full screen
 * (host/events.c).  The mouse positions of the window are mapped back
 * through the same rectangle (HostDisplayWindowToScreen), and the pointer
 * of the game (an SDL cursor) is scaled with the picture.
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
#include "hostfs.h"
#include "host.h"

#define MAX_SCREENS   4
#define FRAME_WIDTH   320               /* before the first screen */
#define FRAME_HEIGHT  200
#define TITLE         "Pools of Darkness"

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
static SDL_Renderer *renderer;          /* NULL: the window surface instead */
static SDL_Texture *texture;
static SDL_Surface *frame;              /* the last frame, 1:1 */
static int sdl_video;

/* phase 7: how the frame is shown in the window */
static struct {
    int amiga_aspect;                   /* POD_ASPECT=amiga */
    int integer;                        /* POD_INTEGER=1 */
    int scale;                          /* POD_SCALE (0: what fits) */
    int fullscreen;                     /* POD_FULLSCREEN=1, F11, Alt+Enter */
    int hidden;                         /* minimized: nothing to draw */
    SDL_Rect view;                      /* where the frame is, output pixels */
    int out_w, out_h;                   /* the output the view was computed for */
    int frame_w, frame_h;               /* and the frame */
    char status[64];                    /* after the title (volume, ...) */
} win;

/* the pointer as the game last set it (SetPointer) */
static struct {
    int set, height, width, x_offset, y_offset;
    uint16_t lines[POINTER_LINES][2];
    uint16_t colours[3];                /* the colours it was made with */
    SDL_Cursor *cursor;
    int scale_x, scale_y;               /* window pixels of a sprite pixel */
} pointer;

static void save_screenshot(void);
static void periodic_shot(void);
static void note_change(void);

static int env_flag(const char *name)
{
    const char *v = getenv(name);

    return v != NULL && *v != '\0' && *v != '0';
}

void HostDisplayInit(void)
{
    const char *v;

    HostCustomInit();
    v = getenv("POD_ASPECT");
    win.amiga_aspect = v != NULL && SDL_strcasecmp(v, "amiga") == 0;
    win.integer = env_flag("POD_INTEGER");
    win.fullscreen = env_flag("POD_FULLSCREEN");
    v = getenv("POD_SCALE");
    win.scale = v != NULL ? atoi(v) : 0;
    if (win.scale < 0 || win.scale > 16)
        win.scale = 0;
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
    if (texture != NULL)
        SDL_DestroyTexture(texture);
    texture = NULL;
    if (renderer != NULL)
        SDL_DestroyRenderer(renderer);
    renderer = NULL;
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

/* ---- the window (phase 7) */

static int frame_width(void)
{
    return frame != NULL ? frame->w : front != NULL ? front->width : FRAME_WIDTH;
}

static int frame_height(void)
{
    return frame != NULL ? frame->h : front != NULL ? front->height : FRAME_HEIGHT;
}

/* the height of a pixel for a width of 1 (the Amiga aspect: 6/5) */
static double aspect_y(void)
{
    return win.amiga_aspect ? 1.2 : 1.0;
}

/* the size of the output (pixels of the renderer or of the window surface) */
static void output_size(int *w, int *h)
{
    *w = *h = 0;
    if (renderer != NULL)
        SDL_GetRendererOutputSize(renderer, w, h);
    else if (window != NULL)
        SDL_GetWindowSize(window, w, h);
}

/* where the frame goes in an output of out_w x out_h: the largest size
 * with its proportions (whole multiples with POD_INTEGER), centred */
static void compute_view(int out_w, int out_h)
{
    int fw = frame_width(), fh = frame_height(), n, w = fw, h = fh;
    double s;

    win.out_w = out_w;
    win.out_h = out_h;
    win.frame_w = fw;
    win.frame_h = fh;
    if (out_w <= 0 || out_h <= 0) {
        win.view.x = win.view.y = 0;
        win.view.w = fw;
        win.view.h = fh;
        return;
    }
    w = 0;
    if (win.integer) {
        for (n = 16; n >= 1 && w == 0; n--) {
            int sy = win.amiga_aspect ? (n * 6 + 2) / 5 : n;

            if (fw * n <= out_w && fh * sy <= out_h) {
                w = fw * n;
                h = fh * sy;
            }
        }
    }
    if (w == 0) {                       /* (also a window smaller than the frame) */
        s = (double)out_w / fw;
        if ((double)out_h / (fh * aspect_y()) < s)
            s = (double)out_h / (fh * aspect_y());
        w = (int)(fw * s + 0.5);
        h = (int)(fh * aspect_y() * s + 0.5);
        if (w < 1)
            w = 1;
        if (h < 1)
            h = 1;
    }
    win.view.w = w;
    win.view.h = h;
    win.view.x = (out_w - w) / 2;
    win.view.y = (out_h - h) / 2;
}

static void update_view(void)
{
    int w, h;

    output_size(&w, &h);
    if (w != win.out_w || h != win.out_h || win.view.w == 0 || frame_width() != win.frame_w
        || frame_height() != win.frame_h)
        compute_view(w, h);
}

/* a point of the window (in window coordinates) to the output and back */
static void window_scale(double *kx, double *ky)
{
    int ww = 0, wh = 0;

    *kx = *ky = 1;
    if (window == NULL)
        return;
    SDL_GetWindowSize(window, &ww, &wh);
    update_view();
    if (ww > 0 && wh > 0 && win.out_w > 0 && win.out_h > 0) {
        *kx = (double)win.out_w / ww;
        *ky = (double)win.out_h / wh;
    }
}

/* the pixel of the frame under a point of the window (outside the picture:
 * beyond its edges; host/events.c clamps the position) */
void HostDisplayWindowToScreen(int wx, int wy, int *x, int *y)
{
    double kx, ky, px, py;

    if (window == NULL) {
        *x = wx;
        *y = wy;
        return;
    }
    window_scale(&kx, &ky);
    px = (wx + 0.5) * kx - win.view.x;
    py = (wy + 0.5) * ky - win.view.y;
    px = px * frame_width() / win.view.w;
    py = py * frame_height() / win.view.h;
    *x = px < 0 ? -1 : (int)px;
    *y = py < 0 ? -1 : (int)py;
}

/* the point of the window at the centre of a pixel of the frame; 0 if
 * there is no window */
int HostDisplayScreenToWindow(int x, int y, int *wx, int *wy)
{
    double kx, ky;

    if (window == NULL)
        return 0;
    window_scale(&kx, &ky);
    *wx = (int)((win.view.x + (x + 0.5) * win.view.w / frame_width()) / kx);
    *wy = (int)((win.view.y + (y + 0.5) * win.view.h / frame_height()) / ky);
    return 1;
}

/* the pointer of the host moved to a pixel of the frame (the game
 * controller moves the pointer: host/events.c) */
void HostDisplayWarpPointer(int x, int y)
{
    int wx, wy;

    if (HostDisplayScreenToWindow(x, y, &wx, &wy)
        && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
        SDL_WarpMouseInWindow(window, wx, wy);
}

static void make_cursor(void);

/* the window pixels of a pixel of the frame, rounded (for the pointer) */
static void cursor_scale(int *sx, int *sy)
{
    double kx, ky;

    *sx = *sy = 3;
    if (window == NULL)
        return;
    window_scale(&kx, &ky);
    *sx = (int)((double)win.view.w / frame_width() / kx + 0.5);
    *sy = (int)((double)win.view.h / frame_height() / ky + 0.5);
    if (*sx < 1)
        *sx = 1;
    if (*sy < 1)
        *sy = 1;
}

/* the size of the window changed (or its full screen state): a new view,
 * and the pointer at the new scale */
void HostDisplayResized(void)
{
    int sx, sy;

    if (window == NULL)
        return;
    win.out_w = win.out_h = 0;
    cursor_scale(&sx, &sy);
    HOST_TRACE("window: output %dx%d, picture %dx%d at %d,%d", win.out_w, win.out_h,
               win.view.w, win.view.h, win.view.x, win.view.y);
    if (pointer.set && (sx != pointer.scale_x || sy != pointer.scale_y))
        make_cursor();
    HostDisplayPresent();
}

void HostDisplayHidden(int hidden)
{
    win.hidden = hidden;
}

void HostDisplayToggleFullscreen(void)
{
    if (window == NULL)
        return;
    win.fullscreen = !win.fullscreen;
    HOST_TRACE("window: %s", win.fullscreen ? "full screen" : "windowed");
    if (SDL_SetWindowFullscreen(window, win.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) != 0)
        HOST_TRACE("window: %s", SDL_GetError());
    HostDisplayResized();
}

/* a note after the title of the window ("volume 60%"); NULL or "" for none */
void HostDisplaySetStatus(const char *text)
{
    char title[sizeof(win.status) + 32];

    if (text != win.status)             /* (OpenScreen gives the note it has) */
        snprintf(win.status, sizeof(win.status), "%s", text != NULL ? text : "");
    if (window == NULL)
        return;
    if (win.status[0] != '\0')
        snprintf(title, sizeof(title), "%s - %s", TITLE, win.status);
    else
        snprintf(title, sizeof(title), "%s", TITLE);
    SDL_SetWindowTitle(window, title);
}

/* the size of the window at the start: POD_SCALE, else the largest whole
 * multiple of the frame that fits the usable area of the desktop (with
 * room for the title bar) */
static void initial_size(int fw, int fh, int *w, int *h)
{
    SDL_Rect usable;
    int n = win.scale;

    if (n == 0) {
        n = 3;
        if (SDL_GetDisplayUsableBounds(0, &usable) == 0) {
            for (n = 16; n > 1; n--)
                if (fw * n <= usable.w && (int)(fh * n * aspect_y() + 0.5) + 40 <= usable.h)
                    break;
        }
    }
    *w = fw * n;
    *h = (int)(fh * n * aspect_y() + 0.5);
}

static void open_window(int fw, int fh)
{
    Uint32 flags = SDL_WINDOW_RESIZABLE;
    int w, h;

    initial_size(fw, fh, &w, &h);
    if (win.fullscreen)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    window = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
    HOST_TRACE("SDL window: %s (%dx%d%s)", window != NULL ? "open" : SDL_GetError(), w, h,
               win.fullscreen ? ", full screen" : "");
    if (window == NULL)
        return;
    SDL_SetWindowMinimumSize(window, fw, fh);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    renderer = SDL_CreateRenderer(window, -1, 0);
    if (renderer == NULL) {
        HOST_TRACE("SDL renderer: %s (the window surface instead)", SDL_GetError());
    } else {
        SDL_RendererInfo info;

        if (SDL_GetRendererInfo(renderer, &info) == 0)
            HOST_TRACE("SDL renderer: %s", info.name);
    }
    HostDisplaySetStatus(win.status);
    SDL_StartTextInput();               /* the characters typed (host/events.c) */
    HostDisplayResized();
}

/* the frame into the window: through the renderer (a texture scaled by
 * it), or scaled into the window surface */
static void draw_window(void)
{
    SDL_Surface *target;
    SDL_Rect r;

    update_view();
    r = win.view;
    if (renderer != NULL) {
        if (texture != NULL) {
            int tw, th;

            SDL_QueryTexture(texture, NULL, NULL, &tw, &th);
            if (tw != frame->w || th != frame->h) {
                SDL_DestroyTexture(texture);
                texture = NULL;
            }
        }
        if (texture == NULL)
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                        SDL_TEXTUREACCESS_STREAMING, frame->w, frame->h);
        if (texture == NULL)
            return;
        SDL_UpdateTexture(texture, NULL, frame->pixels, frame->pitch);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, &r);
        SDL_RenderPresent(renderer);
        return;
    }
    target = SDL_GetWindowSurface(window);
    if (target == NULL)
        return;
    SDL_FillRect(target, NULL, SDL_MapRGB(target->format, 0, 0, 0));
    SDL_BlitScaled(frame, NULL, target, &r);
    SDL_UpdateWindowSurface(window);
}

/* redraws the window from the bitmap of the screen in front */
void HostDisplayPresent(void)
{
    HostBlitterRun();                   /* a blit the game left running */
    build_frame();
    note_change();
    periodic_shot();
    if (window == NULL || frame == NULL || win.hidden)
        return;
    draw_window();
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
    const char *env = HostFsGetenv("POD_SHOTS");      /* (UTF-8: hostfs.c) */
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
    env = HostFsGetenv("POD_SHOTDIR");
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
    /* (SDL opens a UTF-8 name: CreateFileW on Windows) */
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
    const char *file = HostFsGetenv("POD_SCREENSHOT");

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
    if (sdl_video && window == NULL)
        open_window(s->width, s->height);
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
    int x, y, i, sx, sy, blank = 1;

    if (!sdl_video || !pointer.set)
        return;
    pointer_colours(pointer.colours);
    cursor_scale(&sx, &sy);
    pointer.scale_x = sx;
    pointer.scale_y = sy;
    argb[0] = 0;                        /* transparent */
    for (i = 0; i < 3; i++)
        argb[i + 1] = rgb4_to_argb(pointer.colours[i]);
    image = SDL_CreateRGBSurfaceWithFormat(0, 16 * sx, pointer.height * sy, 32,
                                           SDL_PIXELFORMAT_ARGB8888);
    if (image == NULL)
        return;
    SDL_LockSurface(image);
    for (y = 0; y < pointer.height * sy; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)image->pixels + (size_t)y * image->pitch);
        const uint16_t *line = pointer.lines[y / sy];

        for (x = 0; x < 16 * sx; x++) {
            int bit = 15 - x / sx;
            int colour = ((line[0] >> bit) & 1) | (((line[1] >> bit) & 1) << 1);

            row[x] = argb[colour];
            if (colour != 0)
                blank = 0;
        }
    }
    SDL_UnlockSurface(image);
    cursor = NULL;
    if (!blank) {
        int hot_x = -pointer.x_offset * sx, hot_y = -pointer.y_offset * sy;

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

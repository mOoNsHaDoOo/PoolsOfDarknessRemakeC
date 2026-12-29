/* display_test.c - POD_TEST_DISPLAY=1: a test of the display layer that
 * does not need the rest of the game to run (docs/PORTING.md, phase 2).
 *
 *   SDL_VIDEODRIVER=dummy POD_TEST_DISPLAY=1 POD_SCREENSHOT=test.bmp \
 *       POD_DATA=<folder of the game> build/host/pod
 *
 * It opens the display with the code of the game (OpenDisplay), draws
 * with its routines (FillRect and ScrollArea through RectFill and
 * ScrollRaster, PlotPixel with the font of POD_DATA if there is one, the
 * blitter routines of blitter.c through BlitStart) and with blits set up
 * directly (descending mode, area fill), checks each result in the
 * bitplanes, checks that the beam position moves and that DMACON reaches
 * DMACONR, sets the pointer, and shows the picture.  Every check is
 * printed; the exit code is the number of failed checks.
 */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "host.h"
#include "pod_custom.h"

#define ROW_BYTES  40
#define WIDTH      320
#define HEIGHT     200

/* objects of the game that only their own source declares */
extern uint8_t FontGlyphs[][8];
extern uint16_t DefaultPointer[32];

static int failures;

static void check(int ok, const char *what)
{
    printf("display test: %-52s %s\n", what, ok ? "ok" : "FAILED");
    if (!ok)
        failures++;
}

/* the colour of pixel (x, y) of the drawing buffer */
static int colour_at(int x, int y)
{
    int p, colour = 0;

    for (p = 0; p < 4; p++)
        colour |= ((ScreenPlanes[DrawBufferIndex][p][y * ROW_BYTES + (x >> 3)]
                    >> (7 - (x & 7))) & 1) << p;
    return colour;
}

static int rect_is(int top, int left, int bottom, int right, int colour)
{
    int x, y;

    for (y = top; y < bottom; y++)
        for (x = left; x < right; x++)
            if (colour_at(x, y) != colour)
                return 0;
    return 1;
}

static int plane_bit(int plane, int x, int y)
{
    return (ScreenPlanes[DrawBufferIndex][plane][y * ROW_BYTES + (x >> 3)] >> (7 - (x & 7))) & 1;
}

static void text(int row, int column, const char *s, int colour)
{
    for (; *s != '\0'; s++, column += 8)
        PlotPixel((int16_t)row, (int16_t)column, (int16_t)(uint8_t)*s, (int16_t)colour);
}

/* the font of the game, if POD_DATA has it (otherwise the glyphs stay
 * empty and the text is not seen) */
static int load_font(void)
{
    char path[1024];
    FILE *f;
    size_t n;

    if (!HostPath("DISK1:pod.fon", path, sizeof(path), 1))
        return 0;
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    n = fread(FontGlyphs, 1, 96 * 8, f);
    fclose(f);
    return n == 96 * 8;
}

static void test_rectangles(void)
{
    int i;

    FillScreenColour(1);
    check(rect_is(0, 0, HEIGHT, WIDTH, 1), "FillScreenColour (RectFill)");
    for (i = 0; i < 16; i++)
        FillRect(150, (int16_t)(i * 20), 170, (int16_t)(i * 20 + 20), (int16_t)i);
    for (i = 0; i < 16 && rect_is(150, i * 20, 170, i * 20 + 20, i); i++)
        ;
    check(i == 16, "FillRect, the 16 colours");
    FillRect(150, 0, 160, 40, 0x100 | 0x3);      /* complement planes 0 and 1 */
    check(rect_is(150, 0, 160, 20, 3) && rect_is(150, 20, 160, 40, 2)
          && rect_is(160, 20, 170, 40, 1), "FillRect, complement pen");
    ClipLeft = 300;
    FillRect(0, 290, 10, 320, 7);
    check(rect_is(0, 290, 10, 300, 1) && rect_is(0, 300, 10, 320, 7), "FillRect, clipped");
    ResetClipRect();
    FillRect(0, 290, 10, 320, 1);
}

static void test_scroll(void)
{
    FillRect(100, 200, 140, 260, 4);
    FillRect(110, 210, 120, 220, 9);
    /* the contents move 5 rows up and 3 columns left (dy, dx), colour 4 fills */
    ScrollArea(100, 200, 140, 260, 5, 3, 4);
    check(rect_is(105, 207, 115, 217, 9) && colour_at(217, 110) == 4
          && colour_at(206, 110) == 4, "ScrollArea (ScrollRaster)");
    FillRect(100, 200, 140, 260, 1);
}

static void test_blitter(void)
{
    static uint8_t image[16 * 4], mask[16 * 4];
    int x, y, ok;

    for (y = 0; y < 16; y++)
        for (x = 0; x < 4; x++) {
            image[y * 4 + x] = (uint8_t)(0xa5 ^ (y * 17 + x * 3));
            mask[y * 4 + x] = (uint8_t)(x & 1 ? 0x0f : 0xf0);
        }

    /* BlitCopy: D = A, 16 rows of 4 bytes into plane 2 at (20, 32) */
    FillRect(20, 32, 36, 64, 0);
    SelectPlane(2);
    SetDrawPos(20, 32);
    BlitCopy(image, 16, 4, 0);
    ok = 1;
    for (y = 0; y < 16; y++)
        ok &= memcmp(ScreenPlanes[DrawBufferIndex][2] + (20 + y) * ROW_BYTES + 4,
                     image + y * 4, 4) == 0;
    check(ok, "BlitCopy (A to D, modulos)");

    /* BlitMasked: D = mask ? image : screen, into plane 0 cleared to ones */
    FillRect(40, 32, 56, 64, 1);
    SelectPlane(0);
    SetDrawPos(40, 32);
    BlitMasked(image, mask, 16, 4, 0);
    ok = 1;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 4; x++) {
            uint8_t want = (uint8_t)((image[y * 4 + x] & mask[y * 4 + x]) | ~mask[y * 4 + x]);

            ok &= ScreenPlanes[DrawBufferIndex][0][(40 + y) * ROW_BYTES + 4 + x] == want;
        }
    check(ok, "BlitMasked (A mask, B image, C screen)");

    /* BlitShifted: the image ORed in 5 pixels to the right (A shift, the
     * extra word, the masks) */
    FillRect(60, 32, 76, 80, 0);
    SelectPlane(1);
    SetDrawPos(60, 32);
    BlitShifted(image, 16, 4, 0, -1, -1, 5);
    ok = 1;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 48; x++) {
            int from = x - 5;
            int want = from >= 0 && from < 32
                       ? (image[y * 4 + (from >> 3)] >> (7 - (from & 7))) & 1 : 0;

            ok &= plane_bit(1, 32 + x, 60 + y) == want;
        }
    check(ok, "BlitShifted (shift 5, A | C)");

    /* BlitTestOverlap: the zero flag of DMACONR */
    SelectPlane(1);
    SetDrawPos(60, 32);
    check(BlitTestOverlap(image, 16, 4, 0, -1, -1, 5) == 1, "BlitTestOverlap, overlap");
    SetDrawPos(100, 64);
    check(BlitTestOverlap(image, 16, 4, 0, -1, -1, 0) == 0, "BlitTestOverlap, none (BZERO)");

    /* FillPlaneWords: A data register only, 8 rows */
    SelectPlane(3);
    SetDrawPos(80, 96);
    FillPlaneWords(8, 4, 0x5a5a);
    ok = 1;
    for (y = 0; y < 8; y++)
        for (x = 0; x < 4; x++)
            ok &= ScreenPlanes[DrawBufferIndex][3][(80 + y) * ROW_BYTES + 12 + x] == 0x5a;
    check(ok, "FillPlaneWords (A data, D)");

    /* BlitPatternRows: one blit a row, the D pointer goes on by itself */
    {
        static uint16_t patterns[16];

        for (x = 0; x < 16; x++)
            patterns[x] = (uint16_t)(0x1111 * (x & 0xf));
        SelectPlane(3);
        SetDrawPos(90, 96);
        BlitPatternRows(6, 4, patterns, 2);
        ok = 1;
        for (y = 0; y < 6; y++)
            ok &= ScreenPlanes[DrawBufferIndex][3][(90 + y) * ROW_BYTES + 12]
                  == (uint8_t)(0x11 * (2 + y));
        check(ok, "BlitPatternRows (pointer kept between blits)");
    }
}

/* a blit set up by hand: descending, inclusive area fill of two edges a
 * row, in plane 0 of rows 120..127, bytes 20..23 */
static void test_fill(void)
{
    uint8_t *plane = ScreenPlanes[DrawBufferIndex][0];
    int x, y, ok = 1;

    for (y = 120; y < 128; y++) {
        memset(plane + y * ROW_BYTES + 20, 0, 4);
        plane[y * ROW_BYTES + 20] = 0x40;               /* left edge, pixel 161 */
        plane[y * ROW_BYTES + 23] = (uint8_t)(0x80 >> (y - 120));   /* right edge */
    }
    memset(&BlitShadow, 0, sizeof(BlitShadow));
    BlitShadow.regs.con0 = 0x09f0;                      /* A, D: D = A */
    BlitShadow.regs.con1 = 0x0a;                        /* inclusive fill, descending */
    BlitShadow.regs.first_mask = 0xffff;
    BlitShadow.regs.last_mask = 0xffff;
    BlitShadow.regs.a_ptr = plane + 127 * ROW_BYTES + 22;   /* last word */
    BlitShadow.regs.d_ptr = BlitShadow.regs.a_ptr;
    BlitShadow.regs.a_mod = ROW_BYTES - 4;
    BlitShadow.regs.d_mod = ROW_BYTES - 4;
    BlitShadow.regs.size = (8 << 6) | 2;
    BlitStart(0);
    for (y = 120; y < 128; y++)
        for (x = 160; x < 192; x++)
            ok &= plane_bit(0, x, y) == (x >= 161 && x <= 184 + (y - 120));
    check(ok, "descending blit with area fill");
}

static void test_registers(void)
{
    uint16_t line = CUSTOM->vhposr & 0xff00;
    Uint32 start = SDL_GetTicks();

    while ((CUSTOM->vhposr & 0xff00) == line && SDL_GetTicks() - start < 200)
        ;
    check((CUSTOM->vhposr & 0xff00) != line, "VHPOSR moves (sound driver wait)");
    CUSTOM->dmacon = 0x8000 | 0x0003;                   /* audio 0 and 1 on */
    start = SDL_GetTicks();
    while ((CUSTOM->dmaconr & 3) != 3 && SDL_GetTicks() - start < 200)
        ;
    check((CUSTOM->dmaconr & 3) == 3, "DMACON set reaches DMACONR");
    CUSTOM->dmacon = 0x0001;                            /* audio 0 off */
    start = SDL_GetTicks();
    while ((CUSTOM->dmaconr & 3) != 2 && SDL_GetTicks() - start < 200)
        ;
    check((CUSTOM->dmaconr & 3) == 2, "DMACON clear reaches DMACONR");
    CUSTOM->dmacon = 0x0002;                            /* audio 1 off: no sound left on */
    check(!(DMACONR_HIGH_BYTE & BLITTER_BUSY_BIT), "blitter not busy as the game reads it");
}

static void test_pointer(void)
{
    struct PointerSprite sprite;
    int i;

    memset(&sprite, 0, sizeof(sprite));
    for (i = 0; i < 16; i++) {
        sprite.lines[i][0] = DefaultPointer[2 * i];
        sprite.lines[i][1] = DefaultPointer[2 * i + 1];
    }
    SetPointer(ScreenWindow0, &sprite, 16, 16, -1, 0);
    check(SDL_WasInit(SDL_INIT_VIDEO) == 0 || SDL_GetCursor() != NULL, "SetPointer (SDL cursor)");
}

/* the pixels drawn in the window (read back from the renderer) are those
 * of the frame (saved as a shot), the bars black */
static int window_pixels(SDL_Window *window)
{
    SDL_Renderer *renderer = SDL_GetRenderer(window);
    SDL_Surface *shot, *rgb;
    SDL_Rect one;
    uint32_t got, want;
    int i, x, y, ok = 1;

    if (renderer == NULL)
        return 1;                       /* (the window surface: not checked) */
    HostDisplaySaveShot("pod_display_test");
    shot = SDL_LoadBMP("pod_display_test.bmp");
    remove("pod_display_test.bmp");
    if (shot == NULL)
        return 0;
    rgb = SDL_ConvertSurfaceFormat(shot, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(shot);
    if (rgb == NULL)
        return 0;
    HostDisplayPresent();
    for (i = 0; i < 200 && ok; i++) {
        int sx = (i * 41 + 3) % 320, sy = (i * 29 + 1) % 200;

        HostDisplayScreenToWindow(sx, sy, &x, &y);
        one.x = x;
        one.y = y;
        one.w = one.h = 1;
        SDL_RenderReadPixels(renderer, &one, SDL_PIXELFORMAT_ARGB8888, &got, 4);
        want = ((uint32_t *)((uint8_t *)rgb->pixels + sy * rgb->pitch))[sx];
        ok = (got & 0xffffff) == (want & 0xffffff);
    }
    one.x = one.y = 0;                  /* a corner: in a bar */
    one.w = one.h = 1;
    SDL_RenderReadPixels(renderer, &one, SDL_PIXELFORMAT_ARGB8888, &got, 4);
    SDL_FreeSurface(rgb);
    return ok && (got & 0xffffff) == 0;
}

/* phase 7: the window of the dummy driver at a few sizes; the picture is
 * centred, with the proportions of POD_ASPECT, whole multiples with
 * POD_INTEGER=1, and the mouse positions map back to the pixels */
static void test_window(void)
{
    static const int sizes[][2] = { { 1000, 500 }, { 640, 480 }, { 1920, 1080 }, { 400, 300 },
                                    { 960, 600 }, { 1333, 1000 } };
    const char *aspect = getenv("POD_ASPECT");
    const char *integer = getenv("POD_INTEGER");
    double want = aspect != NULL && strcmp(aspect, "amiga") == 0 ? 320.0 / 240 : 320.0 / 200;
    int whole = integer != NULL && *integer == '1';
    SDL_Window *window = NULL;
    char what[96];
    size_t k;
    int id, i, ok;

    for (id = 1; id < 16 && window == NULL; id++)
        window = SDL_GetWindowFromID((Uint32)id);
    if (window == NULL) {
        printf("display test: no window (no SDL video)\n");
        return;
    }
    for (k = 0; k < sizeof(sizes) / sizeof(sizes[0]); k++) {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w, h, ww, wh, x, y;

        SDL_SetWindowSize(window, sizes[k][0], sizes[k][1]);
        HostDisplayResized();
        SDL_GetWindowSize(window, &ww, &wh);
        ok = HostDisplayScreenToWindow(0, 0, &x0, &y0)
             && HostDisplayScreenToWindow(319, 199, &x1, &y1);
        /* (the centres of the corner pixels: the picture is one pixel more) */
        w = (x1 - x0) * 320 / 319;
        h = (y1 - y0) * 200 / 199;
        ok = ok && w > 0 && h > 0 && w <= ww && h <= wh;
        ok = ok && (w >= ww - 2 || h >= wh - 2 || whole);              /* as large as it fits */
        if (whole && want < 1.5) {      /* n x round(1.2 n) for a pixel */
            int n = (w + 1) / 320;

            ok = ok && (h + 1) / 200 == (n * 6 + 2) / 5;
        } else {
            ok = ok && (double)w / h > want * 0.98 && (double)w / h < want * 1.02;
        }
        ok = ok && abs((x0 + x1) - ww) <= 2 && abs((y0 + y1) - wh) <= 2;      /* centred */
        if (whole && ww >= 320 && wh >= 240)
            ok = ok && (w + 1) / 320 * 320 >= w - 1 && (x1 - x0) % 319 <= 1;
        for (i = 0; i < 64 && ok; i++) {
            int sx = (i * 37) % 320, sy = (i * 23) % 200;

            HostDisplayScreenToWindow(sx, sy, &x, &y);
            HostDisplayWindowToScreen(x, y, &x, &y);
            ok = x == sx && y == sy;
        }
        HostDisplayWindowToScreen(0, 0, &x, &y);
        /* (the black bars: their pixels are outside the picture) */
        ok = ok && (x0 - w / 640.0 >= 1 ? x < 0 : x == 0) && (y0 - h / 400.0 >= 1 ? y < 0 : y == 0);
        if (ok && k == 0)
            ok = window_pixels(window);
        snprintf(what, sizeof(what), "window %dx%d: picture %dx%d at %d,%d", ww, wh, w, h,
                 x0, y0);
        check(ok, what);
    }
}

int HostDisplayTest(void)
{
    static const uint8_t colours[16][3] = {
        {0, 0, 0}, {40, 40, 90}, {200, 40, 40}, {40, 160, 40}, {230, 200, 60},
        {60, 120, 220}, {200, 80, 200}, {60, 200, 200}, {240, 240, 240},
        {120, 120, 120}, {255, 140, 0}, {140, 70, 20}, {0, 90, 40},
        {90, 0, 60}, {170, 200, 255}, {255, 255, 160}
    };
    int font;

    printf("display test: POD_TEST_DISPLAY\n");
    OpenDisplay();
    ResetClipRect();
    SetPalette((uint8_t *)colours);
    Palette[17] = 0xc22;                                /* pointer colours */
    Palette[18] = 0x000;
    Palette[19] = 0xfca;
    LoadPalette(1);
    font = load_font();

    test_rectangles();
    test_scroll();
    test_blitter();
    test_fill();
    test_registers();
    test_pointer();
    test_window();

    if (font) {
        text(4, 8, "HOST DISPLAY TEST", 0x18);
        text(16, 8, "RECTFILL SCROLLRASTER BLITTER", 0x1e);
        text(180, 8, failures ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED",
             failures ? 0x12 : 0x13);
    }
    printf("display test: font %s\n", font ? "loaded" : "not found (POD_DATA)");
    HostDisplayPresent();
    printf("display test: %d check(s) failed\n", failures);
    return failures;
}

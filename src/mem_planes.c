/* mem_planes.c - module m54ff0 ($54FF0-$55B50) of the original program.
 *
 * Low-level helpers, most of them written in assembler in the original:
 * the joystick state, the clipping rectangle, memory moves and fills,
 * the unpackers (Huffman, PackBits, LZ), bitplane conversions (chunky
 * pixels to planes, colour translation, the dissolve that merges two
 * screens, packed images with a mask), the input handler entry, the file
 * slots and a yes/no question on the console.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * Loops counted with DBF in the original keep its behaviour for a zero
 * count (65536 rounds), written as do-while on an unsigned word.
 */
#include "pod.h"
#include <stdarg.h>

#define SCREEN_PIXELS      64000U   /* 320 x 200 */
#define DISSOLVE_STEP      0x141    /* the pixel order of the dissolve */
#define FILE_SLOTS         8
#define MODE_NEWFILE       1006
#define KEY_BACKSPACE      8
#define KEY_DELETE         0x7f

/* joystick (open_game_port.c) */
extern int8_t GamePortOpen;                   /* $73E12 */
extern int8_t JoyButtonPressed;               /* $755BC */
extern int8_t JoyButtonDown;                  /* $755BD */
extern int8_t JoystickDir;                    /* $755BE 0 centre, 1-8 */
extern int8_t JoyDeltaX[9];                   /* $73E1C column step of each direction */
extern int8_t JoyDeltaY[9];                   /* $73E25 row step */

/* the clipping rectangle in pixels, and its saved copy */
extern int16_t ClipBottom;                     /* $77DE8 */
extern int16_t ClipTop;                        /* $77DEA */
extern int16_t ClipRight;                      /* $77DEC */
extern int16_t ClipLeft;                       /* $77DEE */
extern int16_t SavedClipBottom, SavedClipRight, SavedClipTop, SavedClipLeft;

extern int32_t FileHandles[FILE_SLOTS];        /* $73E2E -1 = free */

extern __far char FmtRecursive[];           /* $55B48 "%r": format and argument pointer */
extern __far char MsgYes[];                 /* $55B4B */
extern __far char MsgNo[];                  /* $55B50 */

/*
 * JoystickButton   [$54ff0]
 * The fire button is down (0 if the joystick is not open).  The pressed
 * flag is cleared before it is tested (sic), so only the state counts.
 */
int8_t JoystickButton(void)
{
    if (!GamePortOpen)
        return 0;
    GamePortPoll();
    JoyButtonPressed = 0;
    return (int8_t)((JoyButtonDown || JoyButtonPressed) ? 1 : 0);
}

/*
 * JoystickDelta   [$55018]
 * Step of the joystick direction in *dx, *dy; returns the button state.
 */
int16_t JoystickDelta(int16_t *dx, int16_t *dy)
{
    if (!GamePortOpen) {
        *dy = 0;
        *dx = 0;
        return 0;
    }
    GamePortPoll();
    *dx = JoyDeltaX[JoystickDir];
    *dy = JoyDeltaY[JoystickDir];
    return JoystickButton();
}

/*
 * JoystickDirection   [$55064]
 */
int16_t JoystickDirection(void)
{
    if (!GamePortOpen)
        return 0;
    GamePortPoll();
    return JoystickDir;
}

/* an empty rectangle when the clipping leaves nothing */
static void check_clip_empty(void)
{
    if (ClipTop >= ClipBottom || ClipLeft >= ClipRight) {
        ClipRight = 0;
        ClipBottom = 0;
        ClipLeft = 0;
        ClipTop = 0;
    }
}

/*
 * SetClipRect   [$5507a]
 * Clipping rectangle from (top, left) to (bottom, right), virtual
 * coordinates, limited to the screen.
 */
void SetClipRect(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    VirtualToPixel(top, left, (uint8_t *)&ClipTop, (uint8_t *)&ClipLeft);
    VirtualToPixel(bottom, right, (uint8_t *)&ClipBottom, (uint8_t *)&ClipRight);
    if (ClipTop < 0)
        ClipTop = 0;
    if (ClipLeft < 0)
        ClipLeft = 0;
    if (ScreenHeight() < ClipBottom)
        ClipBottom = ScreenHeight();
    if (ScreenWidth() < ClipRight)
        ClipRight = ScreenWidth();
    check_clip_empty();
}

/*
 * ResetClipRect   [$55110]
 * The whole screen.
 */
void ResetClipRect(void)
{
    ClipLeft = 0;
    ClipTop = 0;
    ClipBottom = ScreenHeight();
    ClipRight = ScreenWidth();
}

/*
 * IntersectClipRect   [$5512e]
 * Narrows the clipping rectangle to (top, left)-(bottom, right).
 */
void IntersectClipRect(int16_t top, int16_t left, int16_t bottom, int16_t right)
{
    VirtualToPixel(top, left, (uint8_t *)&top, (uint8_t *)&left);
    VirtualToPixel(bottom, right, (uint8_t *)&bottom, (uint8_t *)&right);
    ClipTop = MaxWord(ClipTop, top);
    ClipLeft = MaxWord(ClipLeft, left);
    ClipBottom = MinWord(ClipBottom, bottom);
    ClipRight = MinWord(ClipRight, right);
    check_clip_empty();
}

/*
 * SaveClipRect   [$551cc]
 */
void SaveClipRect(void)
{
    SavedClipTop = ClipTop;
    SavedClipLeft = ClipLeft;
    SavedClipBottom = ClipBottom;
    SavedClipRight = ClipRight;
}

/*
 * RestoreClipRect   [$551e6]
 */
void RestoreClipRect(void)
{
    ClipTop = SavedClipTop;
    ClipLeft = SavedClipLeft;
    ClipBottom = SavedClipBottom;
    ClipRight = SavedClipRight;
}

/*
 * ReverseBits   [$55200]
 * Doubles the bits of byte 2 of value (bits 16-23): bit n becomes bits
 * 2n and 2n+1 of the result (a pixel row drawn twice as wide).  The
 * original shifts the long and its low word alternately.
 */
int16_t ReverseBits(int32_t value)
{
    uint8_t bits = (uint8_t)(value >> 16);
    uint16_t wide = 0;
    int16_t n;

    for (n = 0; n < 8; n++) {
        if (bits & (1 << n))
            wide |= 3 << (2 * n);
    }
    return (int16_t)wide;
}

/*
 * ChunkyToPlanar4   [$55226]
 * Converts count pixels of 4 bits (two a byte, the high nibble first)
 * into four planes of plane_size bytes from dest: four bytes of pixels
 * give one byte of each plane.
 */
void ChunkyToPlanar4(uint8_t *src, uint8_t *dest, uint16_t plane_size, uint16_t count)
{
    uint8_t *plane1 = dest + plane_size;
    uint8_t *plane2 = plane1 + plane_size;
    uint8_t *plane3 = plane2 + plane_size;
    uint16_t n = (uint16_t)(((int16_t)count >> 2) - 1);
    uint32_t pixels;
    uint8_t b0, b1, b2, b3;
    int16_t bit;

    do {
        pixels = ((uint32_t)src[0] << 24) | ((uint32_t)src[1] << 16) | ((uint32_t)src[2] << 8) | src[3];
        src += 4;
        b0 = b1 = b2 = b3 = 0;
        for (bit = 0; bit < 8; bit++) {         /* bit 0: the last pixel */
            b0 |= ((pixels >> (4 * bit)) & 1) << bit;
            b1 |= ((pixels >> (4 * bit + 1)) & 1) << bit;
            b2 |= ((pixels >> (4 * bit + 2)) & 1) << bit;
            b3 |= ((pixels >> (4 * bit + 3)) & 1) << bit;
        }
        *dest++ = b0;
        *plane1++ = b1;
        *plane2++ = b2;
        *plane3++ = b3;
    } while (n-- != 0);
}

/*
 * HuffmanDecode   [$552e2]
 * Decodes count bytes from src to dest with a table of MakeHuffmanTable:
 * the next 8 bits of the input index the symbol and the code length; a
 * length with bit 7 escapes to the table $200 further on (the symbol is
 * not output and the low 4 bits of the length are consumed).  Returns the
 * address of the first byte not entirely used.
 */
int32_t HuffmanDecode(uint8_t *src, uint8_t *dest, int16_t count, uint8_t *table)
{
    uint16_t bits;             /* the input, its next bits at the top */
    int16_t left = 8;          /* bits of the low byte still to come */
    uint16_t index = 0;        /* table row ($100 steps) + next 8 bits */
    uint16_t n = count - 1;
    uint8_t length;

    bits = *src++ << 8;
    bits |= *src++;
    for (;;) {
        index = (index & 0xff00) | (bits >> 8);
        *dest++ = table[(int16_t)index];
        index += 0x100;
        length = table[(int16_t)index];
        if (length & 0x80) {
            dest--;
            index += 0x100;
            n++;
            length &= 0xf;
        } else {
            index = 0;
        }
        if ((int8_t)length < (int8_t)left) {
            bits <<= length;
            left -= length;
        } else {
            bits <<= left;
            bits = (bits & 0xff00) | *src++;
            length -= left;
            bits <<= length;
            left = 8 - length;
        }
        if (n-- == 0)
            break;
    }
    src--;
    if (left == 8)
        src--;
    return (int32_t)src;
}

/*
 * UnpackBits   [$5535e]
 * PackBits: a control byte n >= 0 is followed by n + 1 bytes to copy, a
 * negative one by a byte to repeat 1 - n times, until count bytes are
 * done.  Returns where the packed data ends.
 */
int32_t UnpackBits(uint8_t *src, uint8_t *dest, int16_t count)
{
    int16_t left = count;
    uint16_t n, k;
    uint8_t c, value;

    do {
        c = *src++;
        if (c & 0x80) {
            n = (uint8_t)-c;
            value = *src++;
            k = n;
            do
                *dest++ = value;
            while (k-- != 0);
        } else {
            n = c;
            k = n;
            do
                *dest++ = *src++;
            while (k-- != 0);
        }
        left -= n;
    } while (--left > 0);
    return (int32_t)src;
}

/*
 * MoveMem   [$553a0]
 * Moves count bytes (up to 65535) from src to dest.
 */
void MoveMem(uint8_t *src, uint8_t *dest, int16_t count)
{
    MoveMemLong(src, dest, (uint32_t)(uint16_t)count);
}

/*
 * SetMem   [$553be]
 * Fills count bytes with value; by longs when dest is even and count a
 * multiple of 4.
 */
void SetMem(uint8_t *dest, int16_t count, int16_t value)
{
    uint16_t n;
    uint32_t fill;

    if (((uint32_t)dest & 1) || (count & 3)) {
        for (n = count; n-- != 0; )
            *dest++ = (uint8_t)value;
        return;
    }
    fill = (uint8_t)value;
    fill |= fill << 8;
    fill |= fill << 16;
    for (n = (uint16_t)count >> 2; n-- != 0; ) {
        *(uint32_t *)dest = fill;
        dest += 4;
    }
}

/* copies one pixel (bit) from one plane to another */
static void copy_plane_bit(uint8_t *from, uint8_t *to, int16_t byte, int16_t bit)
{
    if (from[byte] & (1 << bit))
        to[byte] |= 1 << bit;
    else
        to[byte] &= ~(1 << bit);
}

/* the dissolve order: every pixel of the screen once, scattered */
static uint16_t next_dissolve_pixel(uint16_t pixel)
{
    do {
        pixel = (pixel + 1) * DISSOLVE_STEP;
        if (pixel == 0)
            break;
    } while (pixel >= SCREEN_PIXELS);
    return pixel;
}

/*
 * MergePlanes4   [$55402]
 * Dissolve: copies the screen in planes s0-s3 to planes d0-d3 pixel by
 * pixel, in a scattered order.
 */
void MergePlanes4(uint8_t *s0, uint8_t *s1, uint8_t *s2, uint8_t *s3,
                  uint8_t *d0, uint8_t *d1, uint8_t *d2, uint8_t *d3)
{
    uint16_t pixel = 0;
    int16_t byte, bit;

    do {
        byte = pixel >> 3;
        bit = pixel & 7;
        copy_plane_bit(s0, d0, byte, bit);
        copy_plane_bit(s1, d1, byte, bit);
        copy_plane_bit(s2, d2, byte, bit);
        copy_plane_bit(s3, d3, byte, bit);
        pixel = next_dissolve_pixel(pixel);
    } while (pixel != 0);
}

/*
 * MergePlanes5   [$554a8]
 * The same with five planes.
 */
void MergePlanes5(uint8_t *s0, uint8_t *s1, uint8_t *s2, uint8_t *s3, uint8_t *s4,
                  uint8_t *d0, uint8_t *d1, uint8_t *d2, uint8_t *d3, uint8_t *d4)
{
    uint16_t pixel = 0;
    int16_t byte, bit;

    do {
        byte = pixel >> 3;
        bit = pixel & 7;
        copy_plane_bit(s0, d0, byte, bit);
        copy_plane_bit(s1, d1, byte, bit);
        copy_plane_bit(s2, d2, byte, bit);
        copy_plane_bit(s3, d3, byte, bit);
        copy_plane_bit(s4, d4, byte, bit);
        pixel = next_dissolve_pixel(pixel);
    } while (pixel != 0);
}

/* 20 bytes read whole, then written (they may overlap) */
static void copy_row_half(struct PlaneRowHalf *from, struct PlaneRowHalf *to)
{
    uint32_t l0 = from->longs[0], l1 = from->longs[1], l2 = from->longs[2];
    uint32_t l3 = from->longs[3], l4 = from->longs[4];

    to->longs[0] = l0;
    to->longs[1] = l1;
    to->longs[2] = l2;
    to->longs[3] = l3;
    to->longs[4] = l4;
}

/* copies 40 bytes (a screen row) of a plane, 20 bytes at a time read
 * whole before they are written, as the original does with MOVEM */
static void copy_plane_row(uint8_t *plane, int32_t from, int32_t to)
{
    struct PlaneRow *src = (struct PlaneRow *)&plane[(int16_t)from];
    struct PlaneRow *dst = (struct PlaneRow *)&plane[(int16_t)to];

    copy_row_half(&src->left, &dst->left);
    copy_row_half(&src->right, &dst->right);
}

/*
 * ScrollPlanes   [$55568]
 * Copies rows rows of 40 bytes in four planes from offset from to offset
 * to (offsets as words), both moving by step bytes a row.
 */
void ScrollPlanes(uint8_t *p0, uint8_t *p1, uint8_t *p2, uint8_t *p3, uint16_t from, uint16_t to,
                  int16_t rows, int16_t step)
{
    int32_t src = from, dst = to;
    uint16_t n = rows - 1;

    do {
        copy_plane_row(p0, src, dst);
        copy_plane_row(p1, src, dst);
        copy_plane_row(p2, src, dst);
        copy_plane_row(p3, src, dst);
        src += step;
        dst += step;
    } while (n-- != 0);
}

/*
 * InputHandlerEntry   [$55608]
 * The input handler given to input.device: events in A0, data in A1.
 */
int32_t __asm InputHandlerEntry(register __a0 uint8_t *events, register __a1 void *data)
{
    return InputHandler(events);
}

/*
 * SwapWord   [$5563a]
 * Big/little endian word.
 */
int16_t SwapWord(int16_t value)
{
    return (int16_t)(((uint16_t)value << 8) | ((uint16_t)value >> 8));
}

/*
 * SwapLong   [$55642]
 * Swaps the bytes of each word (the words stay in place but change
 * places through SWAP: the result is fully byte-reversed).
 */
int32_t SwapLong(int32_t value)
{
    uint16_t high = (uint16_t)((uint32_t)value >> 16);
    uint16_t low = (uint16_t)value;

    low = (low << 8) | (low >> 8);
    high = (high << 8) | (high >> 8);
    return (int32_t)(((uint32_t)low << 16) | high);
}

/*
 * ReverseBytes   [$5564e]
 * Mirrors a row of count bytes of pixels: reverses the byte order and the
 * bits of every byte.
 */
void ReverseBytes(uint8_t *row, int16_t count)
{
    uint8_t *front = row, *back = row + count;
    uint8_t c, mirrored;
    uint16_t n;
    int16_t bit;

    n = (uint16_t)count >> 1;
    if (n) {
        n--;
        do {
            c = *--back;
            *back = *front;
            *front++ = c;
        } while (n-- != 0);
    }
    n = count - 1;
    do {
        c = *row;
        mirrored = 0;
        for (bit = 0; bit < 8; bit++) {
            mirrored = (mirrored << 1) | (c & 1);
            c >>= 1;
        }
        *row++ = mirrored;
    } while (n-- != 0);
}

/* the colour (4 or 5 bits) of pixel bit of the plane bytes */
#define PIXEL(b, bit)  (((b) >> (bit)) & 1)

/*
 * TranslatePlanes4   [$556aa]
 * Translates the colours of count bytes of four planes (plane_size bytes
 * apart, from planes) through table (16 entries, low 4 bits used).
 */
void TranslatePlanes4(uint8_t *planes, int16_t plane_size, int16_t count, uint8_t *table)
{
    uint8_t *p0 = planes, *p1 = p0 + plane_size, *p2 = p1 + plane_size, *p3 = p2 + plane_size;
    uint8_t b0, b1, b2, b3, o0, o1, o2, o3, colour;
    int16_t bit;

    while (--count >= 0) {
        b0 = *p0;
        b1 = *p1;
        b2 = *p2;
        b3 = *p3;
        o0 = o1 = o2 = o3 = 0;
        for (bit = 0; bit < 8; bit++) {
            colour = table[PIXEL(b0, bit) | PIXEL(b1, bit) << 1 | PIXEL(b2, bit) << 2
                           | PIXEL(b3, bit) << 3];
            o0 |= PIXEL(colour, 0) << bit;
            o1 |= PIXEL(colour, 1) << bit;
            o2 |= PIXEL(colour, 2) << bit;
            o3 |= PIXEL(colour, 3) << bit;
        }
        *p0++ = o0;
        *p1++ = o1;
        *p2++ = o2;
        *p3++ = o3;
    }
}

/*
 * TranslatePlanes5   [$55722]
 * The same with five planes and 32 entries.
 */
void TranslatePlanes5(uint8_t *planes, int16_t plane_size, int16_t count, uint8_t *table)
{
    uint8_t *p0 = planes, *p1 = p0 + plane_size, *p2 = p1 + plane_size, *p3 = p2 + plane_size;
    uint8_t *p4 = p3 + plane_size;
    uint8_t b0, b1, b2, b3, b4, o0, o1, o2, o3, o4, colour;
    int16_t bit;

    while (--count >= 0) {
        b0 = *p0;
        b1 = *p1;
        b2 = *p2;
        b3 = *p3;
        b4 = *p4;
        o0 = o1 = o2 = o3 = o4 = 0;
        for (bit = 0; bit < 8; bit++) {
            colour = table[PIXEL(b0, bit) | PIXEL(b1, bit) << 1 | PIXEL(b2, bit) << 2
                           | PIXEL(b3, bit) << 3 | PIXEL(b4, bit) << 4];
            o0 |= PIXEL(colour, 0) << bit;
            o1 |= PIXEL(colour, 1) << bit;
            o2 |= PIXEL(colour, 2) << bit;
            o3 |= PIXEL(colour, 3) << bit;
            o4 |= PIXEL(colour, 4) << bit;
        }
        *p0++ = o0;
        *p1++ = o1;
        *p2++ = o2;
        *p3++ = o3;
        *p4++ = o4;
    }
}

/*
 * MoveMemLong   [$557aa]
 * Moves count bytes from src to dest; the areas may overlap (copied
 * backwards when dest is above src).  From 32 bytes on, when both
 * addresses can be made even together, by longs.
 */
void MoveMemLong(uint8_t *src, uint8_t *dest, int32_t count)
{
    uint32_t longs;

    if (count <= 0 || src == dest)
        return;
    if ((int32_t)dest < (int32_t)src) {
        if (count < 32 || (((int32_t)src - (int32_t)dest) & 1)) {
            do
                *dest++ = *src++;
            while (--count);
            return;
        }
        if ((int32_t)dest & 1) {
            *dest++ = *src++;
            count--;
        }
        for (longs = (uint32_t)count >> 2; longs; longs--) {
            *(uint32_t *)dest = *(uint32_t *)src;
            dest += 4;
            src += 4;
        }
        for (count &= 3; count; count--)
            *dest++ = *src++;
    } else {
        src += count;
        dest += count;
        if (count < 32 || (((int32_t)dest - (int32_t)src) & 1)) {
            do
                *--dest = *--src;
            while (--count);
            return;
        }
        if ((int32_t)src & 1) {
            *--dest = *--src;
            count--;
        }
        for (longs = (uint32_t)count >> 2; longs; longs--) {
            src -= 4;
            dest -= 4;
            *(uint32_t *)dest = *(uint32_t *)src;
        }
        for (count &= 3; count; count--)
            *--dest = *--src;
    }
}

/* copies n bytes forwards (a DBF loop: n = 0 copies 65536) */
#define COPY_BYTES(to, from, n)  { uint16_t k_ = (n) - 1; do *(to)++ = *(from)++; while (k_-- != 0); }

/*
 * UnpackLZ   [$558a0]
 * LZ unpacker (GLIB_PACK_LZ).  Control byte c:
 *   0xxxxxxx d: (d >> 3) & 3 literal bytes follow, then (d & 7) + 3
 *               bytes are copied from offset ((d & $E0) << 2 | c) + 1 back;
 *   10xxxxxx d e: e & 3 literals, then (d & $1F) + 3 bytes from offset
 *               ((e & $FC) << 7 | (d & $E0) << 1 | c & $3F) + 1 back;
 *   110lnnnn:  literal bytes: nnnn, or with l = 0 (nnnn + 1) * 4;
 *   111xxxxx:  end.
 * Returns the address after the end code.  The size is not checked.
 */
int32_t UnpackLZ(uint8_t *src, uint8_t *dest)
{
    uint8_t c, d, e;
    uint16_t offset, n;
    uint8_t *from;

    for (;;) {
        c = *src++;
        if (!(c & 0x80)) {
            d = *src++;
            n = ((int8_t)d >> 3) & 3;
            if (n)
                COPY_BYTES(dest, src, n)
            offset = ((d << 2) & 0x380) | c;
            from = dest - offset - 1;
            n = (d & 7) + 3;
            COPY_BYTES(dest, from, n)
        } else if (!(c & 0x40)) {
            d = *src++;
            e = *src++;
            n = e & 3;
            if (n)
                COPY_BYTES(dest, src, n)
            offset = ((d & 0xe0) << 1) | (c & 0x3f) | ((e << 7) & 0x7e00);
            from = dest - offset - 1;
            n = (d & 0x1f) + 3;
            COPY_BYTES(dest, from, n)
        } else if (!(c & 0x20)) {
            n = c & 0xf;
            if (!(c & 0x10))
                n = (n + 1) * 4;
            COPY_BYTES(dest, src, n)
        } else {
            return (int32_t)src;
        }
    }
}

/*
 * DrawPacked4Planes   [$55958]
 * Draws a masked image into four planes (planes: their addresses, plus
 * offset): the image holds a mask and four planes, plane_size bytes
 * apart; rows x bytes, skipping src_skip and dest_skip bytes after each
 * row.
 */
void DrawPacked4Planes(uint8_t *image, uint16_t plane_size, uint8_t **planes, uint16_t offset,
                       int16_t rows, int16_t bytes, uint16_t src_skip, uint16_t dest_skip)
{
    uint8_t *d0 = planes[0] + offset, *d1 = planes[1] + offset;
    uint8_t *d2 = planes[2] + offset, *d3 = planes[3] + offset;
    uint8_t *src, keep;
    uint16_t row = rows - 1, col;

    do {
        col = bytes - 1;
        do {
            src = image++;
            keep = ~*src;
            src += plane_size;
            *d0 = (*d0 & keep) | *src;
            d0++;
            src += plane_size;
            *d1 = (*d1 & keep) | *src;
            d1++;
            src += plane_size;
            *d2 = (*d2 & keep) | *src;
            d2++;
            src += plane_size;
            *d3 = (*d3 & keep) | *src;
            d3++;
        } while (col-- != 0);
        d0 += dest_skip;
        d1 += dest_skip;
        d2 += dest_skip;
        d3 += dest_skip;
        image += src_skip;
    } while (row-- != 0);
}

/*
 * DrawPacked5Planes   [$559dc]
 * The same with five planes.
 */
void DrawPacked5Planes(uint8_t *image, uint16_t plane_size, uint8_t **planes, uint16_t offset,
                       int16_t rows, int16_t bytes, uint16_t src_skip, uint16_t dest_skip)
{
    uint8_t *d0 = planes[0] + offset, *d1 = planes[1] + offset;
    uint8_t *d2 = planes[2] + offset, *d3 = planes[3] + offset, *d4 = planes[4] + offset;
    uint8_t *src, keep;
    uint16_t row = rows - 1, col;

    do {
        col = bytes - 1;
        do {
            src = image++;
            keep = ~*src;
            src += plane_size;
            *d0 = (*d0 & keep) | *src;
            d0++;
            src += plane_size;
            *d1 = (*d1 & keep) | *src;
            d1++;
            src += plane_size;
            *d2 = (*d2 & keep) | *src;
            d2++;
            src += plane_size;
            *d3 = (*d3 & keep) | *src;
            d3++;
            src += plane_size;
            *d4 = (*d4 & keep) | *src;
            d4++;
        } while (col-- != 0);
        d0 += dest_skip;
        d1 += dest_skip;
        d2 += dest_skip;
        d3 += dest_skip;
        d4 += dest_skip;
        image += src_skip;
    } while (row-- != 0);
}

/*
 * FreeFileSlot   [$55a6c]
 * A free slot of FileHandles, -1 if none.
 */
int16_t FreeFileSlot(void)
{
    int16_t slot;

    for (slot = 0; slot < FILE_SLOTS; slot++) {
        if (FileHandles[slot] == -1)
            return slot;
    }
    return -1;
}

/*
 * FileOpenOld   [$55a9a]
 * Opens the file name (mode 1006, MODE_NEWFILE) in a free slot; returns
 * the slot, -1 on failure.
 */
int16_t FileOpenOld(char *name)
{
    int16_t slot;
    int32_t handle;

    slot = FreeFileSlot();
    if (slot < 0)
        return -1;
    handle = Open((int32_t)name, MODE_NEWFILE);
    if (handle == 0)
        return -1;
    FileHandles[slot] = handle;
    return slot;
}

/*
 * FileDelete   [$55ad4]
 * 0 if the file was deleted, -1 if not.
 */
int32_t FileDelete(char *name)
{
    if (DeleteFile((int32_t)name) == 0)
        return -1;
    return 0;
}

/*
 * ConsoleAskYesNo   [$55aea]
 * Prints the question (format and arguments) on the console and waits
 * for y/Y/space (1) or n/N/backspace/delete (0).
 */
int32_t ConsoleAskYesNo(char *format, ...)
{
    va_list args;
    int16_t key;

    va_start(args, format);
    ConsolePrintf(FmtRecursive, format, args);
    for (;;) {
        key = GetKey();
        switch (key) {
        case KEY_BACKSPACE:
        case 'N':
        case 'n':
        case KEY_DELETE:
            ConsolePrintf(MsgNo);
            return 0;
        case ' ':
        case 'Y':
        case 'y':
            ConsolePrintf(MsgYes);
            return 1;
        }
    }
}

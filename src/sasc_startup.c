/* sasc_startup.c - module m5A2DA ($5A2DA-$5A4CE) of the original program.
 *
 * The end of the console code (closing the two console.device requests,
 * writing to a console), the conversion of the "virtual" screen
 * coordinates used by the interface, and the entry code of the Lattice
 * runtime.
 *
 * Virtual coordinates: a value up to 6000 is already a pixel position; a
 * value above it counts from 8000 in units of two pixels (8000 is the
 * origin, 8001 is pixel 2, ...).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * CursorOff2Tail (not code), CallSavingA4, ReturnRestoringA4 and CStartup
 * stay in assembler (asm/m5a2da.asm), see include/sasc_startup.h.
 */
#include "pod.h"

extern struct PodIOStdReq *ConsoleRequest1;     /* $7574A */
extern struct PodIOStdReq *ConsoleRequest2;     /* $75746 */
extern struct PodKeyMapEntry *KeypadKeyMap;     /* $7573E */

#define CMD_WRITE           3
#define KEYMAP_SIZE         0x100       /* the copy of the keymap made by OpenConsole */

#define VIRTUAL_LIMIT       6000        /* above: a virtual coordinate */
#define VIRTUAL_ORIGIN      8000

/*
 * CloseConsole   [$5a2de]
 * Closes console.device for both requests, frees their reply ports and
 * the requests, and the keymap copy.
 */
void CloseConsole(void)
{
    CloseDevice((int32_t)ConsoleRequest1);
    DeletePort(ConsoleRequest1->reply_port);
    DeleteStdIO(ConsoleRequest1);
    CloseDevice((int32_t)ConsoleRequest2);
    DeletePort(ConsoleRequest2->reply_port);
    DeleteStdIO(ConsoleRequest2);
    FreeMem((int32_t)KeypadKeyMap, KEYMAP_SIZE);
}

/*
 * ConsoleWrite   [$5a336]
 * Writes length bytes at data to the console of the request (waits).
 */
void ConsoleWrite(void *request, int32_t data, int16_t length)
{
    struct PodIOStdReq *req = request;

    req->command = CMD_WRITE;
    req->data = (void *)data;
    req->io_length = length;
    DoIO((int32_t)req);
}

/*
 * VirtualToPixel   [$5a362]
 * Converts a virtual position to pixels: *pixel_y, *pixel_x (words).
 */
void VirtualToPixel(int16_t y, int16_t x, void *pixel_y, void *pixel_x)
{
    int16_t *out_y = pixel_y;
    int16_t *out_x = pixel_x;

    if (y > VIRTUAL_LIMIT)
        *out_y = (y - VIRTUAL_ORIGIN) * 2;
    else
        *out_y = y;
    if (x > VIRTUAL_LIMIT)
        *out_x = (x - VIRTUAL_ORIGIN) * 2;
    else
        *out_x = x;
}

/*
 * VirtualDistance   [$5a3a4]
 * The distance of the pixel position (y, x) from the virtual position
 * (origin_y, origin_x), in units of two pixels (rounded down).  Only the
 * origin is converted: y and x are pixels already.
 */
void VirtualDistance(int16_t origin_y, int16_t origin_x, int16_t y, int16_t x, void *half_dy, void *half_dx)
{
    VirtualToPixel(origin_y, origin_x, &origin_y, &origin_x);
    *(int16_t *)half_dy = (int16_t)(y - origin_y) >> 1;
    *(int16_t *)half_dx = (int16_t)(x - origin_x) >> 1;
}

/*
 * VirtualOffsetToPixel   [$5a3dc]
 * The pixel position of (origin + offset): the origin is a virtual
 * position, the offsets dy, dx are pixels, or virtual (relative to 8000)
 * when above 6000.
 */
void VirtualOffsetToPixel(int16_t origin_y, int16_t origin_x, int16_t dy, int16_t dx, void *pixel_y, void *pixel_x)
{
    int16_t *out_y = pixel_y;
    int16_t *out_x = pixel_x;

    VirtualToPixel(origin_y, origin_x, &origin_y, &origin_x);
    if (dy > VIRTUAL_LIMIT)
        *out_y = (dy - VIRTUAL_ORIGIN) * 2 + origin_y;
    else
        *out_y = origin_y + dy;
    if (dx > VIRTUAL_LIMIT)
        *out_x = (dx - VIRTUAL_ORIGIN) * 2 + origin_x;
    else
        *out_x = origin_x + dx;
}

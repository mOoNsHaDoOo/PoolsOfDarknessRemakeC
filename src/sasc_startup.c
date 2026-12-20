/* sasc_startup.c - module m5A2DA ($5A2DA-$5A4CE) of the original program.
 *
 * The end of the console code (closing the two console.device requests,
 * writing to a console), the conversion of the "virtual" screen
 * coordinates used by the interface, and the entry code of the Lattice
 * runtime.
 *
 * Virtual coordinates: a value up to 6000 is already a pixel position; a
 * value above it counts from 8000 in units of two pixels (8000 is the
 * origin, 8001 is pixel 2, ...).  Positions are (y, x): the row first.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * CursorOff2Tail (not code), CallSavingA4, ReturnRestoringA4 and CStartup
 * stay in assembler (asm/m5a2da.asm), see include/sasc_startup.h.
 */
#include "pod.h"
#include "pod_amiga.h"


#define KEYMAP_SIZE         0x100       /* the copy of the keymap made by OpenConsole */

#define VIRTUAL_LIMIT       6000        /* above: a virtual coordinate */

/*
 * CloseConsole   [$5a2de]
 * Closes console.device for both requests, frees their reply ports and
 * the requests, and the keymap copy.
 */
void CloseConsole(void)
{
    CloseDevice(ConsoleRequestWin1);
    DeletePort(ConsoleRequestWin1->reply_port);
    DeleteStdIO(ConsoleRequestWin1);
    CloseDevice(ConsoleRequestWin0);
    DeletePort(ConsoleRequestWin0->reply_port);
    DeleteStdIO(ConsoleRequestWin0);
    FreeMem(KeypadKeyMap, KEYMAP_SIZE);
}

/*
 * ConsoleWrite   [$5a336]
 * Writes length bytes at data to the console of the request (waits).
 */
void ConsoleWrite(void *request, char *data, int16_t length)
{
    struct PodIOStdReq *req = request;

    req->command = CMD_WRITE;
    req->data = data;
    req->io_length = length;
    DoIO(req);
}

/*
 * VirtualToPixel   [$5a362]
 * Converts a virtual position to pixels: *pixel_y, *pixel_x (words).
 */
void VirtualToPixel(int16_t y, int16_t x, int16_t *pixel_y, int16_t *pixel_x)
{
    if (y > VIRTUAL_LIMIT)
        *pixel_y = (y - VIRTUAL_ORIGIN) * 2;
    else
        *pixel_y = y;
    if (x > VIRTUAL_LIMIT)
        *pixel_x = (x - VIRTUAL_ORIGIN) * 2;
    else
        *pixel_x = x;
}

/*
 * VirtualDistance   [$5a3a4]
 * The distance of the pixel position (y, x) from the virtual position
 * (origin_y, origin_x), in units of two pixels (rounded down).  Only the
 * origin is converted: y and x are pixels already.
 */
void VirtualDistance(int16_t origin_y, int16_t origin_x, int16_t y, int16_t x, int16_t *half_dy,
                     int16_t *half_dx)
{
    VirtualToPixel(origin_y, origin_x, &origin_y, &origin_x);
    *half_dy = (int16_t)(y - origin_y) >> 1;
    *half_dx = (int16_t)(x - origin_x) >> 1;
}

/*
 * VirtualOffsetToPixel   [$5a3dc]
 * The pixel position of (origin + offset): the origin is a virtual
 * position, the offsets dy, dx are pixels, or virtual (relative to 8000)
 * when above 6000.
 */
void VirtualOffsetToPixel(int16_t origin_y, int16_t origin_x, int16_t dy, int16_t dx,
                          int16_t *pixel_y, int16_t *pixel_x)
{
    VirtualToPixel(origin_y, origin_x, &origin_y, &origin_x);
    if (dy > VIRTUAL_LIMIT)
        *pixel_y = (dy - VIRTUAL_ORIGIN) * 2 + origin_y;
    else
        *pixel_y = origin_y + dy;
    if (dx > VIRTUAL_LIMIT)
        *pixel_x = (dx - VIRTUAL_ORIGIN) * 2 + origin_x;
    else
        *pixel_x = origin_x + dx;
}

/* wait_gadget_event.c - module m58a8a ($58A8A-$58D6A) of the original program.
 *
 * One step of a dialog: draw what changed, handle a click (the gadget
 * under the mouse tracks it) or a key (the gadget with that hotkey), set
 * the mouse pointer of the gadget under the mouse.  Also the end of the
 * dialog and messages to one gadget.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"

extern Gadget *GadgetTable;             /* $77F8A */
extern int16_t GadgetCount;                /* $7572C */
extern uint8_t GadgetsActive;             /* $7572B */
extern int16_t WaitPointerImage;           /* $7385E pointer library (< 0: the default pointers) */
extern int16_t WaitPointerFrame;           /* $77D98 its normal pointer (+1: outside the gadgets) */

extern __far char MsgBadGadgetIndex[];  /* $58D4E */

#define HANDLER(g)      (*(CODE *)(g)->handler)

#define BUTTON_LEFT     1
#define BUTTON_RIGHT    2
#define BUTTON_ANY      7

/* the mouse pointer: the gadget's own (if found and it has one) or the
 * normal pointer, another one outside the gadgets; < 0: the system arrow */
static void ShowGadgetPointer(Gadget *g, int16_t found)
{
    int16_t image;

    if (found) {
        if (g->pointer_image != 0)
            image = g->pointer_image;
        else
            image = WaitPointerImage < 0 ? 1 : WaitPointerFrame;
    } else {
        image = WaitPointerImage < 0 ? 2 : WaitPointerFrame + 1;
    }
    if (image >= 0)
        SetPointerFromImage(WaitPointerImage < 0 ? 0 : WaitPointerImage, image);
    else
        SetPointerImage(NULL);
}

/* In WaitGadgetEvent and UpdateGadgetPointer the message and the
 * addresses of x, y are kept in register variables: the handlers are
 * called with D0, D1 and A1 as the original leaves them (D0: the result
 * of the previous call), which tools/difftest.py compares when a handler
 * pointer is not a function of the game. */

/*
 * WaitGadgetEvent   [$58a8a]
 * Index of the gadget chosen when it has GADF_EXIT, otherwise -1.  A click
 * or a key that no gadget takes gives the error buzz.
 */
int16_t WaitGadgetEvent(void)
{
    int16_t x, y;
    register int16_t *px = &x, *py = &y;
    register int16_t message, arg;
    register int16_t i;
    int16_t clicked, key;
    Gadget *g;

    SelectDrawBuffer(1);
    DrawGadgets(0);
    clicked = InputMouseClick(BUTTON_ANY, (int32_t)px, (int32_t)py);
    message = GMSG_HIT;
    for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
        if ((int16_t)HANDLER(g)(g, message, x, y))
            break;
    }
    if (clicked) {
        if (i < GadgetCount) {
            message = GMSG_TRACK;
            if ((int16_t)HANDLER(g)(g, message, x, y)) {
                message = GMSG_ACTIVATE;
                HANDLER(g)(g, message, x, y);
                if (g->flags & GADF_EXIT)
                    return i;
                g->flags &= ~GADF_DRAWN;
            }
        } else {
            ErrorBuzz();
        }
    }
    ShowGadgetPointer(g, i < GadgetCount);
    if (InputKeyPressed()) {
        key = InputGetKey();
        message = GMSG_HOTKEY;
        for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
            if ((int16_t)HANDLER(g)(g, message, key))
                break;
        }
        if (i < GadgetCount) {
            /* flash it pressed and choose it */
            message = GMSG_SET_FLAG + 3;
            HANDLER(g)(g, message);
            message = GMSG_DRAW;
            HANDLER(g)(g, message);
            message = GMSG_ACTIVATE;
            arg = -1;
            HANDLER(g)(g, message, arg);
            message = GMSG_CLEAR_FLAG + 3;
            HANDLER(g)(g, message);
            if (g->flags & GADF_EXIT)
                return i;
        } else {
            ErrorBuzz();
        }
    }
    return -1;
}

/*
 * UpdateGadgetPointer   [$58c28]
 * Sets the pointer of the gadget under the mouse; returns its index (-1:
 * none).
 */
int16_t UpdateGadgetPointer(void)
{
    int16_t x, y;
    register int16_t *px = &x, *py = &y;
    register int16_t message = GMSG_HIT;
    register int16_t i;
    Gadget *g;

    InputMousePos((int32_t)px, (int32_t)py);
    for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
        if ((int16_t)HANDLER(g)(g, message, x, y))
            break;
    }
    if (i < GadgetCount) {
        ShowGadgetPointer(g, 1);
    } else {
        ShowGadgetPointer(g, 0);
        i = -1;
    }
    return i;
}

/*
 * EndGadgets   [$58cd6]
 * Sends GMSG_END to all the gadgets; the dialog is over.  The original
 * pushes only the first three arguments (GadgetBroadcast then reads its
 * own return address as the two message words); GMSG_END has no
 * arguments, so zeros are passed here.
 */
void EndGadgets(void)
{
    GadgetBroadcast(0, GadgetCount - 1, GMSG_END, 0, 0);
    GadgetsActive = 0;
}

/*
 * GadgetMessage   [$58cf0]
 * Sends a message with two word arguments to the gadget with this index.
 */
void GadgetMessage(int16_t index, int16_t message, ...)
{
    va_list ap;
    int16_t arg1, arg2;
    Gadget *g;

    if (!GadgetsActive)
        return;
    if (index < 0 || index >= GadgetCount) {
        ShowError((int32_t)MsgBadGadgetIndex, index, GadgetCount);
        return;
    }
    va_start(ap, message);
    arg1 = va_arg(ap, int16_t);
    arg2 = va_arg(ap, int16_t);
    va_end(ap);
    g = &GadgetTable[index];
    HANDLER(g)(g, message, arg1, arg2);
}

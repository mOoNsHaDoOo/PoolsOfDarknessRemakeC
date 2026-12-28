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


extern __far char MsgBadGadgetIndex[];  /* $58D4E */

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
 * addresses of y, x are kept in register variables: the handlers are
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
    int16_t y, x;
    register int16_t *py = &y, *px = &x;
    register int16_t message, arg;
    register int16_t i;
    int16_t clicked, key;
    Gadget *g;

    SelectDrawBuffer(1);
    DrawGadgets(0);
    clicked = InputMouseClick(MOUSE_ANY, py, px);
    message = GMSG_HIT;
    for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
        if ((int16_t)GADGET_HANDLER4(g, message, y, x))
            break;
    }
    if (clicked) {
        if (i < GadgetCount) {
            message = GMSG_TRACK;
            if ((int16_t)GADGET_HANDLER4(g, message, y, x)) {
                message = GMSG_ACTIVATE;
                GADGET_HANDLER4(g, message, y, x);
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
            if ((int16_t)GADGET_HANDLER3(g, message, key))
                break;
        }
        if (i < GadgetCount) {
            /* flash it pressed and choose it */
            message = GMSG_SET_FLAG + 3;
            GADGET_HANDLER2(g, message);
            message = GMSG_DRAW;
            GADGET_HANDLER2(g, message);
            message = GMSG_ACTIVATE;
            arg = -1;
            GADGET_HANDLER3(g, message, arg);
            message = GMSG_CLEAR_FLAG + 3;
            GADGET_HANDLER2(g, message);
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
 * Never called by the game (docs/UNUSED.md).
 */
int16_t UpdateGadgetPointer(void)
{
    int16_t y, x;
    register int16_t *py = &y, *px = &x;
    register int16_t message = GMSG_HIT;
    register int16_t i;
    Gadget *g;

    InputMousePos(py, px);
    for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
        if ((int16_t)GADGET_HANDLER4(g, message, y, x))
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
        ShowError(MsgBadGadgetIndex, index, GadgetCount);
        return;
    }
    va_start(ap, message);
    arg1 = VA_ARG_WORD(ap);
    arg2 = VA_ARG_WORD(ap);
    va_end(ap);
    g = &GadgetTable[index];
    GADGET_HANDLER4(g, message, arg1, arg2);
}

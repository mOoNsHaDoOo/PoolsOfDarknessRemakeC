/* draw_gadgets.c - module m589be ($589BE-$58A8A) of the original program.
 *
 * Drawing the gadgets of the dialog and its event loop.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern Gadget *GadgetTable;             /* $77F8A */
extern int16_t GadgetCount;                /* $7572C */
extern uint8_t GadgetsDrawn;              /* $7572A the gadgets received GMSG_INIT */
extern uint8_t GadgetsActive;             /* $7572B */

extern __far char MsgNotInDialog[];     /* $58A70 */

/* SAS/C builtin: the value of a register (dos.h) */
extern int32_t __builtin_getreg(int);
#define REG_D2  2

/* The original calls GadgetBroadcast with three words only: as the
 * arguments of GMSG_INIT (which no handler reads) the gadgets get the next
 * two words of the stack, the caller's D2 that the function saved there.
 * Here they are passed explicitly: caller_d2 is read on entry, before the
 * function changes D2. */
#define BroadcastInit(caller_d2) \
    GadgetBroadcast(0, GadgetCount - 1, GMSG_INIT, \
                    (int16_t)((uint32_t)(caller_d2) >> 16), (int16_t)(caller_d2))

/*
 * DrawGadgets   [$589be]
 * Sends GMSG_INIT the first time, then draws the gadgets that changed
 * (all of them with `all').
 */
void DrawGadgets(int16_t all)
{
    int32_t caller_d2 = __builtin_getreg(REG_D2);
    int16_t i;
    Gadget *g;

    if (!GadgetsDrawn) {
        BroadcastInit(caller_d2);
        GadgetsDrawn = 1;
    }
    for (i = 0, g = GadgetTable; i < GadgetCount; i++, g++) {
        if ((int8_t)all || !(g->flags & GADF_DRAWN))
            (*(CODE *)g->handler)(g, GMSG_DRAW);
    }
}

/*
 * RunGadgets   [$58a1a]
 * Runs the dialog until a gadget with GADF_EXIT is chosen (returns its
 * index); `idle', if given, is called between the events and ends the
 * dialog too when it returns a value >= 0.
 */
int16_t RunGadgets(uint8_t *idle)
{
    int32_t caller_d2 = __builtin_getreg(REG_D2);
    int16_t result;

    if (!GadgetsActive) {
        ShowError((int32_t)MsgNotInDialog);
    } else if (!GadgetsDrawn) {
        BroadcastInit(caller_d2);
        GadgetsDrawn = 1;
    }
    for (;;) {
        result = WaitGadgetEvent();
        if (result >= 0)
            return result;
        if (idle != NULL) {
            result = (int16_t)(*(CODE *)idle)();
            if (result >= 0)
                return result;
        }
    }
}

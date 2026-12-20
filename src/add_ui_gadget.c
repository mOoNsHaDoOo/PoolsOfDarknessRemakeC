/* add_ui_gadget.c - module m58776 ($58776-$589BE) of the original program.
 *
 * Building the gadget list of a dialog: BeginGadgets starts an empty list
 * in GadgetBuffer, AddUiGadget adds gadgets described by a list of word
 * tags with their arguments, ended by 0.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stdarg.h>
#include "pod.h"


extern __far char MsgTooManyGadgets[];  /* $589A0 */

/*
 * MainHookNop   [$58776]
 * Empty hook called by the main loop just before shutdown.
 */
void MainHookNop(void)
{
}

/*
 * SetGadgetClass   [$58778]
 * Replaces the handler of a class (when handler is not 0); returns the
 * previous one.
 */
GadgetHandler *SetGadgetClass(int16_t class_number, GadgetHandler *handler)
{
    GadgetHandler *old = GadgetClasses[class_number - 1];

    if (handler != NULL)
        GadgetClasses[class_number - 1] = handler;
    return old;
}

/*
 * BeginGadgets   [$587b0]
 * Starts building a new dialog: the gadget table is emptied (GadgetTable
 * back to GadgetBuffer), gadgets active and not yet drawn.
 */
void BeginGadgets(void)
{
    GadgetTable = GadgetBuffer;
    GadgetCount = 0;
    GadgetsActive = 1;
    GadgetsDrawn = 0;
}

/*
 * AddUiGadget   [$587c6]
 * Reads the tags: a class tag (1..8) adds a gadget, the others set a field
 * of the last gadget added.  The original keeps the tag being decoded in
 * the first argument.
 * The tags $18..$1E clear bit (tag - $10) instead of (tag - $18), which is
 * outside the flags byte: they do nothing (sic).
 */
void AddUiGadget(int16_t kind, ...)
{
    va_list ap;
    Gadget *g = &GadgetTable[GadgetCount - 1];

    va_start(ap, kind);
    for (;; kind = va_arg(ap, int16_t)) {
        switch (kind) {
        case G_END:
            va_end(ap);
            return;
        case G_BUTTON: case G_RADIO_GROUP: case G_RADIO: case G_CHECK_BOX:
        case G_AREA: case G_LABEL: case G_KEY_HANDLER: case G_CUSTOM:
            if (GadgetCount >= MaxGadgets) {
                ShowError(MsgTooManyGadgets, GadgetCount, MaxGadgets);
                va_end(ap);
                return;
            }
            GadgetCount++;
            g++;
            SetMem(g, sizeof(Gadget), 0);
            if (kind == G_CUSTOM) {
                g->handler = va_arg(ap, GadgetHandler *);
                break;
            }
            g->handler = GadgetClasses[kind - 1];
            if (kind == G_RADIO_GROUP) {
                g->height = va_arg(ap, int16_t);
            } else if (kind == G_KEY_HANDLER) {
                g->callback = va_arg(ap, GadgetCallback *);
            } else {
                g->top = va_arg(ap, int16_t);
                g->left = va_arg(ap, int16_t);
                if (kind == G_AREA) {
                    g->height = va_arg(ap, int16_t);
                    g->width = va_arg(ap, int16_t);
                } else {
                    g->text = va_arg(ap, char *);
                }
            }
            break;
        case GMSG_SET_FLAG:     case GMSG_SET_FLAG + 1: case GMSG_SET_FLAG + 2:
        case GMSG_SET_FLAG + 3: case GMSG_SET_FLAG + 4: case GMSG_SET_FLAG + 5:
        case GMSG_SET_FLAG + 6:
            g->flags |= 1 << (kind - GMSG_SET_FLAG);
            break;
        case GMSG_CLEAR_FLAG:     case GMSG_CLEAR_FLAG + 1: case GMSG_CLEAR_FLAG + 2:
        case GMSG_CLEAR_FLAG + 3: case GMSG_CLEAR_FLAG + 4: case GMSG_CLEAR_FLAG + 5:
        case GMSG_CLEAR_FLAG + 6:
            g->flags &= ~(1 << (kind - GMSG_SET_FLAG));     /* sic */
            break;
        case GMSG_HOTKEY1:
            g->hotkey = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_HOTKEY2:
            g->hotkey2 = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_CALLBACK:
            g->callback = va_arg(ap, GadgetCallback *);
            break;
        case GMSG_VALUE:
            g->value = va_arg(ap, int16_t *);
            break;
        case GMSG_WIDTH:
            g->width = va_arg(ap, int16_t);
            break;
        case GMSG_IMAGE:
            g->picture = va_arg(ap, int16_t);
            break;
        case GMSG_COLOUR:
            g->colour = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_TEXT:
            g->text = va_arg(ap, char *);
            break;
        case GMSG_POSITION:
            g->top = va_arg(ap, int16_t);
            g->left = va_arg(ap, int16_t);
            break;
        case GMSG_POINTER:
            g->pointer_image = va_arg(ap, int16_t);
            break;
        case GMSG_HEIGHT:
            g->height = va_arg(ap, int16_t);
            break;
        }
    }
}

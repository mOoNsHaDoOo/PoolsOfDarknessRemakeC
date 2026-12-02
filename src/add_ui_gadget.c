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

extern Gadget *GadgetTable;             /* $77F8A gadgets of the current dialog */
extern Gadget *GadgetBuffer;            /* $7572E */
extern int16_t GadgetCount;                /* $7572C */
extern int16_t MaxGadgets;                 /* $75732 */
extern uint8_t GadgetsDrawn;              /* $7572A */
extern uint8_t GadgetsActive;             /* $7572B */
extern uint32_t GadgetClasses[7];              /* $73F46 handler of each class (1..7) */

extern __far char MsgTooManyGadgets[];  /* $589A0 */

/* AddUiGadget tags (the others are the GMSG_ set messages, with the same
 * arguments; GMSG_CLASS and GMSG_HANDLER are not accepted) */
#define TAG_END          0
#define TAG_BUTTON       1              /* x, y, text */
#define TAG_RADIO_GROUP  2              /* number of buttons */
#define TAG_RADIO        3              /* x, y, text */
#define TAG_CHECK_BOX    4              /* x, y, text */
#define TAG_AREA         5              /* x, y, width, height */
#define TAG_LABEL        6              /* x, y, text */
#define TAG_HOTKEY       7              /* callback */
#define TAG_CUSTOM       8              /* handler */

/*
 * MainHookNop   [$58776]
 */
void MainHookNop(void)
{
}

/*
 * SetGadgetClass   [$58778]
 * Replaces the handler of a class (when handler is not 0); returns the
 * previous one.
 */
int32_t SetGadgetClass(int16_t class_number, uint8_t *handler)
{
    uint32_t old = GadgetClasses[class_number - 1];

    if (handler != NULL)
        GadgetClasses[class_number - 1] = (uint32_t)handler;
    return (int32_t)old;
}

/*
 * BeginGadgets   [$587b0]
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
        case TAG_END:
            va_end(ap);
            return;
        case TAG_BUTTON: case TAG_RADIO_GROUP: case TAG_RADIO: case TAG_CHECK_BOX:
        case TAG_AREA: case TAG_LABEL: case TAG_HOTKEY: case TAG_CUSTOM:
            if (GadgetCount >= MaxGadgets) {
                ShowError((int32_t)MsgTooManyGadgets, GadgetCount, MaxGadgets);
                va_end(ap);
                return;
            }
            GadgetCount++;
            g++;
            SetMem((uint8_t *)g, sizeof(Gadget), 0);
            if (kind == TAG_CUSTOM) {
                g->handler = va_arg(ap, uint32_t);
                break;
            }
            g->handler = GadgetClasses[kind - 1];
            if (kind == TAG_RADIO_GROUP) {
                g->width = va_arg(ap, int16_t);
            } else if (kind == TAG_HOTKEY) {
                g->callback = va_arg(ap, uint32_t);
            } else {
                g->x = va_arg(ap, int16_t);
                g->y = va_arg(ap, int16_t);
                if (kind == TAG_AREA) {
                    g->width = va_arg(ap, int16_t);
                    g->height = va_arg(ap, int16_t);
                } else {
                    g->text = va_arg(ap, uint32_t);
                }
            }
            break;
        case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16:
            g->flags |= 1 << (kind - GMSG_SET_FLAG);
            break;
        case 0x18: case 0x19: case 0x1a: case 0x1b: case 0x1c: case 0x1d: case 0x1e:
            g->flags &= ~(1 << (kind - GMSG_SET_FLAG));     /* sic */
            break;
        case GMSG_HOTKEY1:
            g->hotkey = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_HOTKEY2:
            g->hotkey2 = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_CALLBACK:
            g->callback = va_arg(ap, uint32_t);
            break;
        case GMSG_VALUE:
            g->value = va_arg(ap, uint32_t);
            break;
        case GMSG_HEIGHT:
            g->height = va_arg(ap, int16_t);
            break;
        case GMSG_IMAGE:
            g->image = va_arg(ap, int16_t);
            break;
        case GMSG_COLOUR:
            g->colour = (uint8_t)va_arg(ap, int16_t);
            break;
        case GMSG_TEXT:
            g->text = va_arg(ap, uint32_t);
            break;
        case GMSG_POSITION:
            g->x = va_arg(ap, int16_t);
            g->y = va_arg(ap, int16_t);
            break;
        case GMSG_POINTER:
            g->pointer_image = va_arg(ap, int16_t);
            break;
        case GMSG_WIDTH:
            g->width = va_arg(ap, int16_t);
            break;
        }
    }
}

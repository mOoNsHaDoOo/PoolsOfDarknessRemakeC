/* add_ui_gadget.h - module m58776 ($58776-$589BE): building the gadget
 * list of a dialog.  Hand-written interface of src/add_ui_gadget.c. */
#ifndef POD_ADD_UI_GADGET_H
#define POD_ADD_UI_GADGET_H

/* the entries of a gadget list for AddUiGadget: a kind, then its words */
#define G_BUTTON         1      /* x, y, label */
#define G_RADIO_GROUP    2      /* number of buttons */
#define G_RADIO          3      /* x, y, label */
#define G_AREA           5      /* x, y, width, height */
#define G_CUSTOM         8      /* handler */
#define G_SET_FLAG(n)    (0x10 + (n))
#define G_HOTKEY         0x20
#define G_HOTKEY2        0x21
#define G_CALLBACK       0x22
#define G_VALUE          0x23   /* pointer to the value edited */
#define G_HEIGHT         0x24
#define G_IMAGE          0x25
#define G_COLOUR         0x26
#define G_POSITION       0x28   /* x, y */
#define G_WIDTH          0x2a

/* virtual coordinates of the dialogs (see VirtualDistance) */
#define G_CENTRE         0x1f44 /* the centre */
#define BUTTON_X         0x1f9e /* the column of buttons on the right */

void MainHookNop(void);
GadgetHandler *SetGadgetClass(int16_t class_number, GadgetHandler *handler);
void BeginGadgets(void);
void AddUiGadget(int16_t kind, ...);

#endif

/* add_ui_gadget.h - module m58776 ($58776-$589BE): building the gadget
 * list of a dialog.  Hand-written interface of src/add_ui_gadget.c. */
#ifndef POD_ADD_UI_GADGET_H
#define POD_ADD_UI_GADGET_H

/* Positions and sizes of the gadgets are virtual coordinates (see
 * sasc_startup.h), the row first and then the column, as everywhere in the
 * interface code.
 *
 * AddUiGadget tags, in a list ended by G_END.  A kind (1..8) adds a gadget
 * of the standard class with that number, followed by its arguments; the
 * other tags are the GMSG_ set messages (gadget_handlers.h), with the same
 * arguments, applied to the gadget added last. */
#define G_END            0
#define G_BUTTON         1      /* top, left, label */
#define G_RADIO_GROUP    2      /* number of buttons */
#define G_RADIO          3      /* top, left, label */
#define G_CHECK_BOX      4      /* top, left, label */
#define G_AREA           5      /* top, left, height, width */
#define G_LABEL          6      /* top, left, label */
#define G_KEY_HANDLER    7      /* callback that gets the keys */
#define G_CUSTOM         8      /* handler */
#define G_SET_FLAG(n)    (GMSG_SET_FLAG + (n))     /* bit n of Gadget.flags */
#define G_CLEAR_FLAG(n)  (GMSG_CLEAR_FLAG + (n))   /* does nothing (sic, AddUiGadget) */
#define G_HOTKEY         GMSG_HOTKEY1   /* key */
#define G_HOTKEY2        GMSG_HOTKEY2   /* key */
#define G_CALLBACK       GMSG_CALLBACK  /* function */
#define G_VALUE          GMSG_VALUE     /* pointer to the value edited */
#define G_WIDTH          GMSG_WIDTH
#define G_IMAGE          GMSG_IMAGE
#define G_COLOUR         GMSG_COLOUR
#define G_TEXT           GMSG_TEXT      /* string */
#define G_POSITION       GMSG_POSITION  /* top, left */
#define G_HEIGHT         GMSG_HEIGHT

/* virtual coordinates of the dialogs (see VirtualDistance) */
#define G_INSET          0x1f44 /* 4 units (8 pixels, a text cell) in from the top or left edge */
#define BUTTON_ROW       0x1f9e /* top of the row of buttons at the bottom of the screen (pixel
                                   188) */

void MainHookNop(void);
GadgetHandler *SetGadgetClass(int16_t class_number, GadgetHandler *handler);
void BeginGadgets(void);
void AddUiGadget(int16_t kind, ...);

#endif

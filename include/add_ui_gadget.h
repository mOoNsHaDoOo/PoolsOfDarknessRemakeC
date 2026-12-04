/* add_ui_gadget.h - module m58776 ($58776-$589BE): building the gadget
 * list of a dialog.  Hand-written interface of src/add_ui_gadget.c. */
#ifndef POD_ADD_UI_GADGET_H
#define POD_ADD_UI_GADGET_H

void MainHookNop(void);
GadgetHandler *SetGadgetClass(int16_t class_number, GadgetHandler *handler);
void BeginGadgets(void);
void AddUiGadget(int16_t kind, ...);

#endif

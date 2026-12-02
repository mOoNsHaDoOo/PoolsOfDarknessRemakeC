/* wait_gadget_event.h - module m58A8A ($58A8A-$58D6A): one event of the
 * dialog (click, hotkey), the mouse pointer over the gadgets, messages to
 * one gadget.  Hand-written interface of src/wait_gadget_event.c. */
#ifndef POD_WAIT_GADGET_EVENT_H
#define POD_WAIT_GADGET_EVENT_H

int16_t WaitGadgetEvent(void);
int16_t UpdateGadgetPointer(void);
/* EndGadgets [$58CD6] (in assembler): sends GMSG_END to all the gadgets
 * and ends the dialog.  It calls GadgetBroadcast with three words only, so
 * the two message arguments are its own return address, which C cannot
 * pass without knowing the frame the compiler makes. */
void EndGadgets(void);
void GadgetMessage(int16_t index, int16_t message, ...);

#endif

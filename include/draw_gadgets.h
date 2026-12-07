/* draw_gadgets.h - module m589BE ($589BE-$58A8A): drawing the gadgets of
 * the dialog and its event loop.  Hand-written interface of
 * src/draw_gadgets.c. */
#ifndef POD_DRAW_GADGETS_H
#define POD_DRAW_GADGETS_H

void DrawGadgets(int16_t all);
int16_t RunGadgets(int16_t (*idle)(void));

#endif

/* list_box.h - module m33fc6 ($33FC6-$351EA): the menu that picks the
 * character for a sheet command, the double click timer, the hit points of
 * the levels, the scrolling list box of the menus (ListMenu) and the
 * request for the save disk.  Hand-written interface of src/list_box.c. */
#ifndef POD_LIST_BOX_H
#define POD_LIST_BOX_H

#include "pod_shared.h"


int16_t PickCharacterMenu(void);
void ResetDoubleClickTimer(void);
int8_t IsDoubleClick(void);
int8_t MaxPossibleHitPoints(struct Player *pl);
void AdjustLevelHitPoints(struct Player *pl, int16_t class_mask, int16_t classes, int16_t adding);
int8_t ConHpAdjustment(struct Player *pl, int16_t cls);
int16_t ListBoxCount(struct ListBox *box);
int16_t ListBoxScrollTo(int16_t first, int16_t selected, int16_t redraw, struct ListBox *box);
void ListBoxPageScroll(int16_t gadget);
void ListBoxClick(int16_t gadget, int16_t x, int16_t y);
int32_t ListBoxKeys(int16_t gadget, int16_t key);
void ListBoxScrollBar(int16_t gadget, int16_t part);
void ListBoxInit(struct ListBox *box, int16_t keep_selection);
int16_t ListBoxSelect(int16_t n, int16_t clicked, struct ListBox *box);
int8_t ListBoxMove(int16_t delta, struct ListBox *box);
int8_t RequestSaveDisk(void);

#endif

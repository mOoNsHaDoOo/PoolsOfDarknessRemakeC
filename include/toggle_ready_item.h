/* toggle_ready_item.h - module m31fb6 ($31FB6-$3237A): readying and
 * removing an item, and the special powers a readied item gives.
 * Hand-written interface of src/toggle_ready_item.c. */
#ifndef POD_TOGGLE_READY_ITEM_H
#define POD_TOGGLE_READY_ITEM_H

void ApplyItemSpecial(struct Item *item, int16_t readying);
void ToggleReadyItem(struct Item *item);

#endif

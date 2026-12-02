/* join_items.h - module m32616 ($32616-$32A52): joining the scrolls a
 * character carries into one bundle.  Hand-written interface of
 * src/join_items.c. */
#ifndef POD_JOIN_ITEMS_H
#define POD_JOIN_ITEMS_H

int16_t CountPartyContainerItems(void);
void JoinItems(struct Item *item);

#endif

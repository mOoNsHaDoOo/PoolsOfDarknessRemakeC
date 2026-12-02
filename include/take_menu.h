/* take_menu.h - module m3e44c ($3E44C-$3E76E): taking money and items
 * from the treasure.  Hand-written interface of src/take_menu.c. */
#ifndef POD_TAKE_MENU_H
#define POD_TAKE_MENU_H

void TakeItemsMenu(uint8_t *answer, struct Item **selected, struct Item **cursor, uint16_t *top);
void PickUpItems(void);
void TakeMenu(uint8_t *money, uint8_t *items);

#endif

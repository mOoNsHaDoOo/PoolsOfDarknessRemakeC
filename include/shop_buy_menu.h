/* shop_buy_menu.h - module m3f1c6 ($3F1C6-$3F49A): the list of the goods
 * of a shop, giving a bought item to the current character.
 * Hand-written interface of src/shop_buy_menu.c. */
#ifndef POD_SHOP_BUY_MENU_H
#define POD_SHOP_BUY_MENU_H

void ShopBuyMenu(uint8_t *choice, Item **chosen, Item **selected, uint16_t *cursor);
void AddItemToPlayer(Item *item, uint8_t *refused);

#endif

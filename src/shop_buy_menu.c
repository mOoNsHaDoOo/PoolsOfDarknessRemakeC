/* shop_buy_menu.c - module m3f1c6 ($3F1C6-$3F49A) of the original program.
 *
 * Buying in a shop: the list of the goods on sale with their prices, and
 * giving a bought item to the current character.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in (as <dos.h>, which clashes with pod_types.h): the value
 * a register holds at this point */
extern int32_t __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D2 2

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle holding other items */
#define MAX_BUNDLED      120    /* items the party can keep in bundles */
#define PRICE_COLUMN      30    /* the prices end at this column of a line */

extern Item *TreasureItems;             /* $76C4C goods of the shop */
extern char *ShopListTitle;             /* $734CE title of the list */
extern uint8_t *ShopListMenuText;       /* $73556 entries of the menu under the list */
extern char ShopBlankLine[];            /* $7355E a line of blanks */
extern uint8_t ShopListRedraw;          /* $74FF2 the list must be drawn again */
extern __far char FmtShopPriceU[];      /* $3F39A "%u" */
extern __far char FmtShopPrice[];       /* $3F39D "%d" */
extern __far char MsgTooManyBundles2[];  /* $3F47C */
extern __far char MsgOverloaded2[];      /* $3F48E */

/*
 * ShopBuyMenu   [$3f1c6]
 * Writes the price at the end of the name of every item on sale (the
 * value scaled by the shop's price mode, times the quantity), lets the
 * player choose one in the list, then rebuilds the item names.
 * *choice gets the key/entry chosen, *chosen the item highlighted;
 * 'selected' and 'cursor' are kept by the list between calls.
 */
void ShopBuyMenu(uint8_t *choice, Item **chosen, Item **selected, uint16_t *cursor)
{
    Item *it, *list;
    uint16_t price;
    uint8_t length, i;
    char line[31];
    char price_text[17];

    for (it = TreasureItems; it != NULL; it = it->next) {
        strcpy(line, ShopBlankLine);
        if (it->value == 0)
            it->value = 1;
        switch (GameVars->shop_price_mode) {
        case 0x01: price = it->value >> 4; break;
        case 0x02: price = it->value >> 3; break;
        case 0x04: price = it->value >> 2; break;
        case 0x08: price = it->value >> 1; break;
        case 0x20: price = it->value * 2;  break;
        case 0x40: price = it->value << 2; break;
        case 0x80: price = it->value << 3; break;
        default:   price = it->value;      break;
        }
        FormatTo((int32_t)price_text, (int32_t)FmtShopPriceU, price);
        if (it->quantity > 1)
            price *= it->quantity;
        if (price == 0)
            price = 1;
        strcpy(price_text, (char *)FormatText((int32_t)FmtShopPrice, price));

        /* the price right-aligned at PRICE_COLUMN, the name at the start */
        length = (uint8_t)strlen(price_text);
        for (i = 0; i < length; i++)
            line[PRICE_COLUMN - length + i] = price_text[i];
        length = (uint8_t)strlen(it->name);
        for (i = 0; i < length; i++)
            line[i] = it->name[i];
        strcpy(it->name, line);
    }

    list = TreasureItems;
    MenuSelection = 0;
    MenuInitEntries(1);
    *choice = ListMenu((int32_t)ShopListTitle, (int32_t)ShopListMenuText, 1, 1, 38, 18,
                       (Player *)list, 1, 0, &ShopListRedraw,
                       (uint8_t *)cursor, (uint8_t *)selected);
    *chosen = *selected;

    for (it = TreasureItems; it != NULL; it = it->next)
        PrintItemName(0, 0, it, 0, 0, 0, 0);    /* rebuilds the name */
}

/*
 * AddItemToPlayer   [$3f3a0]
 * Gives a copy of the item to the current character, at the end of his
 * items, unless the party would carry more than 120 bundled items or he
 * is overloaded (*refused = 1 then).  A grouped item is joined with the
 * same items he has.  When he had no items the original joins with
 * whatever register D2 held on entry (sic): the copy is kept in another
 * register in that case; the value of D2 is taken here with getreg().
 */
void AddItemToPlayer(Item *item, uint8_t *refused)
{
    Item *copy = (Item *)getreg(REG_D2);
    Item *last;

    if (item->type == ITEM_CONTAINER &&
        (int16_t)(CountPartyContainerItems() + item->quantity) > MAX_BUNDLED) {
        ShowStatus((int32_t)MsgTooManyBundles2);
        *refused = 1;
        return;
    }
    if (CannotCarry(CurrentPlayer, 1, (Player *)item)) {
        ShowStatus((int32_t)MsgOverloaded2);
        *refused = 1;
        return;
    }
    *refused = 0;
    last = CurrentPlayer->items;
    if (last == NULL) {
        last = (Item *)NewItem();
        *last = *item;
        last->next = NULL;
        CurrentPlayer->items = last;
    } else {
        while (last->next != NULL)
            last = last->next;
        copy = (Item *)NewItem();
        *copy = *item;
        copy->next = NULL;
        last->next = copy;
    }
    if (item->quantity != 0)
        JoinItems((Player *)copy);
    RecalcStats(CurrentPlayer);
}

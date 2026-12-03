/* sell_item.c - module m32d7a ($32D7A-$330F4) of the original program.
 *
 * "Sell" in the item screen of a shop: the shopkeeper offers half the
 * value of the item (for a group: of each piece, arrows and bolts by the
 * score).  An item worth nothing can be left to him.  Coins the character
 * cannot carry go to the money pool.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char FmtIllGiveYou[];       /* $32FCA */
extern __far char MsgWillYouSell[];      /* $32FF7 */
extern __far char FmtSellIt[];           /* $33006 */
extern __far char FmtSellThem[];         /* $3300D */
extern __far char FmtWorthlessOne[];     /* $33016 */
extern __far char MsgDisposeOfIt[];      /* $33032 */
extern __far char FmtWorthlessMany[];    /* $33052 */
extern __far char MsgDiscardThem[];      /* $33069 */
extern __far char MsgSold[];             /* $3308A */
extern __far char MsgGiveToMySons[];     /* $33090 */
extern __far char MsgIllTakeThem[];      /* $330B2 */
extern __far char MsgMoneyToPool[];      /* $330CD */

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle of scrolls */
#define TYPE_ARROWS      0x1e   /* sold by the score */
#define TYPE_BOLTS       0x0c

static void show_box(char *text)
{
    PrintTextBox(1, 0x15, 0x26, 0x16, 4, 0, 1, (uint8_t *)text);
}

/*
 * SellItem   [$32d7a]
 */
void SellItem(struct Item *item)
{
    uint16_t price = 0;
    uint16_t pool;
    int32_t carried;               /* platinum the character can take */
    char question[41];

    if (item->value > 0)
        price = item->value >> 1;
    if (item->quantity > 1 && item->type != ITEM_CONTAINER) {
        if (item->type == TYPE_ARROWS || item->type == TYPE_BOLTS)
            price = (uint16_t)(item->quantity * price) / 20;
        else
            price = item->quantity * price;
    }

    PrintItemName((int16_t)((uint32_t)SheetPlayer >> 16), (int16_t)(uint32_t)SheetPlayer, item, 0, 0, 0, 0);
    if (price > 0) {
        show_box((char *)FormatText((int32_t)FmtIllGiveYou, price, item));
        strcpy(question, MsgWillYouSell);
        if (item->quantity < 2 || item->type == ITEM_CONTAINER)
            strcpy(question, (char *)FormatText((int32_t)FmtSellIt, question));
        else
            strcpy(question, (char *)FormatText((int32_t)FmtSellThem, question));
    } else if (item->quantity < 2) {
        show_box((char *)FormatText((int32_t)FmtWorthlessOne, item));
        strcpy(question, MsgDisposeOfIt);
    } else {
        show_box((char *)FormatText((int32_t)FmtWorthlessMany, item));
        strcpy(question, MsgDiscardThem);
    }

    /* (the original pushes one more word, 1, that AskYesNo ignores) */
    if (AskYesNo((uint8_t *)question)) {
        if (price > 0)
            ShowStatus((int32_t)MsgSold);
        else if (item->quantity < 2)
            ShowStatus((int32_t)MsgGiveToMySons);
        else
            ShowStatus((int32_t)MsgIllTakeThem);
        DestroyItem(CurrentPlayer, (Player *)item);
        pool = price;
        if (WouldBeOverloaded(CurrentPlayer, (uint32_t)pool, (uint8_t *)&carried)) {
            ShowStatus((int32_t)MsgMoneyToPool);
            CurrentPlayer->platinum += (uint16_t)carried;
            price = price - (uint16_t)carried;
            PooledMoney[COIN_PLATINUM] += (uint32_t)price;
        } else {
            CurrentPlayer->platinum += price;
        }
    }
    ClearTextArea(1, 0x15, 0x26, 0x16);
}

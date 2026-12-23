/* sell_item.c - module m32d7a ($32D7A-$330F4) of the original program.
 *
 * The sell command of a shop's item screen: the shopkeeper offers half the
 * value of the item (for a group: of each piece, arrows and bolts by the
 * score; Champions of Krynn divided every group by 20).  An item worth
 * nothing can be left to him.  Coins the character cannot carry go to the
 * money pool.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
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

static void show_box(char *text)
{
    PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                 COLOUR_WARNING, 0, 1, text);
}

/*
 * SellItem   [$32d7a]
 * Sells the item to the shop for half its value (times the quantity; for
 * arrows and bolts per 20), or gets rid of a worthless one, after asking.
 * The platinum the character cannot carry goes to the pooled money.
 */
void SellItem(struct Item *item)
{
    uint16_t price = 0;
    uint16_t amount;
    uint32_t carried;              /* platinum the character can take */
    char question[41];

    if (item->value > 0)
        price = item->value >> 1;
    if (item->quantity > 1 && item->type != IT_BUNDLE) {
        if (item->type == IT_ARROWS || item->type == IT_BOLTS)
            price = (uint16_t)(item->quantity * price) / 20;
        else
            price = item->quantity * price;
    }

    /* PrintItemName takes the owner as two words */
    PrintItemName((int16_t)(ADDR_TO_ULONG(SheetPlayer) >> 16), (int16_t)ADDR_TO_ULONG(SheetPlayer),
                  item, 0, 0, 0, 0);
    if (price > 0) {
        show_box(FormatText(FmtIllGiveYou, price, item));
        strcpy(question, MsgWillYouSell);
        if (item->quantity < 2 || item->type == IT_BUNDLE)
            strcpy(question, FormatText(FmtSellIt, question));
        else
            strcpy(question, FormatText(FmtSellThem, question));
    } else if (item->quantity < 2) {
        show_box(FormatText(FmtWorthlessOne, item));
        strcpy(question, MsgDisposeOfIt);
    } else {
        show_box(FormatText(FmtWorthlessMany, item));
        strcpy(question, MsgDiscardThem);
    }

    /* (the original pushes one more word, 1, that AskYesNo ignores) */
    if (AskYesNo(question)) {
        if (price > 0)
            ShowStatus(MsgSold);
        else if (item->quantity < 2)
            ShowStatus(MsgGiveToMySons);
        else
            ShowStatus(MsgIllTakeThem);
        DestroyItem(CurrentPlayer, item);
        amount = price;
        if (WouldBeOverloaded(CurrentPlayer, (uint32_t)amount, &carried)) {
            ShowStatus(MsgMoneyToPool);
            CurrentPlayer->platinum += (uint16_t)carried;
            price = price - (uint16_t)carried;
            PooledMoney[COIN_PLATINUM] += (uint32_t)price;
        } else {
            CurrentPlayer->platinum += price;
        }
    }
    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
}

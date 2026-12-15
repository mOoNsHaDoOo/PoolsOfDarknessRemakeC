/* trade_item.c - module m3237a ($3237A-$32426) of the original program.
 *
 * The trade command of the item screen: the item goes to another party
 * member, if he can carry it.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgTradeWithWhom[];    /* $3240A */
extern __far char MsgOverloaded[];       /* $3241B */

/*
 * TradeItem   [$3237a]
 * Gives the item to another character (the last trade partner first):
 * refused when he cannot carry it; a copy goes to him, the original is
 * destroyed, and his statistics are recomputed.
 */
void TradeItem(struct Item *item)
{
    struct Player *to = LastTradePartner;

    RedrawScreen();
    ChooseCharacter(MsgTradeWithWhom, 1, 1, &to);
    if (to == NULL)
        return;
    LastTradePartner = to;
    if (CannotCarry(to, 0, item)) {
        ShowStatus(MsgOverloaded);
        return;
    }
    GiveItemCopy(to, item);
    if (item->type == IT_BUNDLE)
        item->contents = NULL;          /* the scrolls now belong to the copy */
    DestroyItem(CurrentPlayer, item);
    RecalcStats(to);
}

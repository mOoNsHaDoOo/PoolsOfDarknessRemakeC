/* trade_item.c - module m3237a ($3237A-$32426) of the original program.
 *
 * "Trade" in the item screen: the item goes to another party member, if he
 * can carry it.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgTradeWithWhom[];    /* $3240A */
extern __far char MsgOverloaded[];       /* $3241B */

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle of scrolls */

/*
 * TradeItem   [$3237a]
 */
void TradeItem(struct Item *item)
{
    struct Player *to = LastTradePartner;

    RedrawScreen();
    ChooseCharacter((int32_t)MsgTradeWithWhom, 1, 1, (uint8_t *)&to);
    if (to == NULL)
        return;
    LastTradePartner = to;
    if (CannotCarry(to, 0, item)) {
        ShowStatus((int32_t)MsgOverloaded);
        return;
    }
    GiveItemCopy(to, (Player *)item);
    if (item->type == ITEM_CONTAINER)
        item->contents = NULL;          /* the scrolls now belong to the copy */
    DestroyItem(CurrentPlayer, (Player *)item);
    RecalcStats(to);
}

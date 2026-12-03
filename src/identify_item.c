/* identify_item.c - module m330f4 ($330F4-$3335C) of the original program.
 *
 * "Id" in the item screen of a shop: for 20 platinum pieces (taken from
 * the money pool when the character has too few) the shopkeeper tells the
 * true name of the item.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgOutOfTheBundle[];   /* $33296 */
extern __far char FmtIdentifyOffer[];    /* $332C8 */
extern __far char MsgIsItADeal[];        /* $332F5 */
extern __far char MsgNotEnoughMoney[];   /* $33304 */
extern __far char FmtNothingNew[];       /* $33315 */
extern __far char FmtLooksLike[];        /* $3333D */

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle of scrolls */
#define IDENTIFY_PRICE   20
#define UNIDENTIFIED     7      /* Item.ident_flags: name words still hidden */

static void show_box(char *text)
{
    PrintTextBox(1, 0x15, 0x26, 0x16, 4, 0, 1, (uint8_t *)text);
}

/*
 * IdentifyItem   [$330f4]
 * *redraw: set when the name of the item changed.
 */
void IdentifyItem(struct Item *item, uint8_t *redraw)
{
    int8_t paid = 0;
    int32_t platinum;

    if (item->type == ITEM_CONTAINER) {
        show_box(MsgOutOfTheBundle);
        return;
    }
    PrintItemName((int16_t)((uint32_t)SheetPlayer >> 16), (int16_t)(uint32_t)SheetPlayer, item, 0, 0, 0, 0);
    show_box((char *)FormatText((int32_t)FmtIdentifyOffer, item));
    /* (the original pushes one more word, 1, that AskYesNo ignores) */
    if (AskYesNo((uint8_t *)MsgIsItADeal)) {
        platinum = CurrentPlayer->platinum;
        if (platinum >= IDENTIFY_PRICE) {
            paid = 1;
            CurrentPlayer->platinum -= IDENTIFY_PRICE;
        } else if (PooledMoney[COIN_PLATINUM] + platinum >= IDENTIFY_PRICE) {
            paid = 1;
            CurrentPlayer->platinum = 0;
            PooledMoney[COIN_PLATINUM] -= IDENTIFY_PRICE - platinum;
        } else {
            ShowStatus((int32_t)MsgNotEnoughMoney);
            WaitShort();
        }
    }
    if (paid) {
        if ((item->ident_flags & UNIDENTIFIED) == 0) {
            show_box((char *)FormatText((int32_t)FmtNothingNew, item));
        } else {
            item->ident_flags &= ~UNIDENTIFIED;
            PrintItemName((int16_t)((uint32_t)SheetPlayer >> 16), (int16_t)(uint32_t)SheetPlayer,
                          item, 0, 0, 0, 0);
            show_box((char *)FormatText((int32_t)FmtLooksLike, item));
            *redraw = 1;
        }
    }
    if (paid)
        WaitShort();
    ClearTextArea(1, 0x15, 0x26, 0x16);
}

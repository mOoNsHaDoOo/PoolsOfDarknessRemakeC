/* identify_item.c - module m330f4 ($330F4-$3335C) of the original program.
 *
 * The identify command of a shop's item screen: for 20 platinum pieces
 * (taken from the money pool when the character has too few) the shopkeeper
 * tells the true name of the item.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char MsgOutOfTheBundle[];   /* $33296 */
extern __far char FmtIdentifyOffer[];    /* $332C8 */
extern __far char MsgIsItADeal[];        /* $332F5 */
extern __far char MsgNotEnoughMoney[];   /* $33304 */
extern __far char FmtNothingNew[];       /* $33315 */
extern __far char FmtLooksLike[];        /* $3333D */

#define IDENTIFY_PRICE   20

static void show_box(char *text)
{
    PrintTextBox(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM,
                 COLOUR_WARNING, 0, 1, text);
}

/*
 * IdentifyItem   [$330f4]
 * *redraw: set when the name of the item changed.
 */
void IdentifyItem(struct Item *item, uint8_t *redraw)
{
    int8_t paid = 0;
    int32_t platinum;

    if (item->type == IT_BUNDLE) {
        show_box(MsgOutOfTheBundle);
        return;
    }
    PrintItemName((int16_t)(ADDR_TO_ULONG(SheetPlayer) >> 16), (int16_t)ADDR_TO_ULONG(SheetPlayer),
                  item, 0, 0, 0, 0);
    show_box(FormatText(FmtIdentifyOffer, item));
    /* (the original pushes one more word, 1, that AskYesNo ignores) */
    if (AskYesNo(MsgIsItADeal)) {
        platinum = CurrentPlayer->platinum;
        if (platinum >= IDENTIFY_PRICE) {
            paid = 1;
            CurrentPlayer->platinum -= IDENTIFY_PRICE;
        } else if (PooledMoney[COIN_PLATINUM] + platinum >= IDENTIFY_PRICE) {
            paid = 1;
            CurrentPlayer->platinum = 0;
            PooledMoney[COIN_PLATINUM] -= IDENTIFY_PRICE - platinum;
        } else {
            ShowStatus(MsgNotEnoughMoney);
            WaitShort();
        }
    }
    if (paid) {
        if ((item->ident_flags & IDENT_NAME_WORDS) == 0) {
            show_box(FormatText(FmtNothingNew, item));
        } else {
            item->ident_flags &= ~IDENT_NAME_WORDS;
            PrintItemName((int16_t)(ADDR_TO_ULONG(SheetPlayer) >> 16),
                          (int16_t)ADDR_TO_ULONG(SheetPlayer), item, 0, 0, 0, 0);
            show_box(FormatText(FmtLooksLike, item));
            *redraw = 1;
        }
    }
    if (paid)
        WaitShort();
    ClearTextArea(TEXT_BOX_LEFT, TEXT_BOX_LOW_TOP, BOX_RIGHT, TEXT_BOX_BOTTOM);
}

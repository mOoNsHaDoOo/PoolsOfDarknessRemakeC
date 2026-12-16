/* give_money.c - module m3b7fc ($3B7FC-$3B8A4) of the original program.
 *
 * Trading coins between two party members.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgOverloaded3[];      /* $3B898 */

/* PLAYER_COINS (share_pooled_money.h): the coins of a character as an
 * array indexed by coin type, platinum, gems, jewelry (Player +$4C...) */

/*
 * GiveMoney   [$3b7fc]
 * Moves amount coins of the given type from *from to *to, unless the
 * receiver cannot carry them.
 */
void GiveMoney(struct Player **from, struct Player **to, int32_t amount, int16_t coin_type)
{
    int8_t type = (int8_t)coin_type;

    if ((int32_t)(uint16_t)MaxEncumbrance(*to) < (int32_t)(*to)->encumbrance + amount) {
        ShowStatus(MsgOverloaded3);
        WaitShort();
        FlushKeys();
        return;
    }
    PLAYER_COINS(*from)[type] -= (uint16_t)amount;
    SubtractEncumbrance(*from, (int16_t)amount);
    PLAYER_COINS(*to)[type] += (uint16_t)amount;
    AddEncumbrance(*to, (int16_t)amount);
}

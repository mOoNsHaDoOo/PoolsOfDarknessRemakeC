/* spell_resurrection.c - module m43200 ($43200-$43264) of the original program.
 *
 * The cleric spell Resurrection: brings a dead character back to life
 * with full hit points (raise dead, on the contrary, leaves him at 1).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgIsResurrected[];    /* $43254 (misspelt in the game) */

/*
 * SpellResurrection   [$43200]
 * Works only on a dead character with some constitution left whose race
 * byte, read signed, is above RACE_ELF: elves (race 0) cannot come back,
 * nor a race byte of $80 or more; monsters (race 6 and up) can.
 */
void SpellResurrection(void)
{
    struct Player *target = FirstSpellTarget;

    if (target->status == STATUS_DEAD && target->ability[AB_CON].base != 0 &&
        (int8_t)target->race > RACE_ELF) {
        RemoveEffect(target, EF_POISONED, NULL);
        target->status = STATUS_OKAY;
        target->active = 1;
        target->hp = target->hp_max;
        PlayerMessage(target, MsgIsResurrected, PANEL_MESSAGE_ROW, 1);
    }
}

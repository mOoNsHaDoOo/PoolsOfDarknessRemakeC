/* petrifying_touch.c - module m25344 ($25344-$253BE) of the original program.
 *
 * Effect handlers (see snakes_effect.c) of monster attacks that poison or
 * petrify the creature they hit.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern struct Player *ActionTarget;     /* $77918 target of the current action */

extern __far char MsgTurnedToStone2[];  /* $253AA */

#define SAVE_VS_PETRIFY     1

/*
 * EffectPoisonAttack   [$25344]
 * The target of the attack is poisoned (no bonus to its saving throw).
 */
void EffectPoisonAttack(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        PoisonOnHit(pl, 0);
}

/*
 * EffectPetrifyingTouch   [$2535a]
 * The target of the attack turns to stone unless it saves.
 */
void EffectPetrifyingTouch(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL || (uint8_t)removing)
        return;
    ActionTarget = pl->turn->target;
    if (!SavingThrow(ActionTarget, SAVE_VS_PETRIFY, 0))
        KnockOut(ActionTarget, STATUS_PETRIFIED, (int32_t)MsgTurnedToStone2);
}

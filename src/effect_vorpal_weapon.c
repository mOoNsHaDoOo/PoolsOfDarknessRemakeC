/* effect_vorpal_weapon.c - module m26624 ($26624-$26678) of the original program.
 *
 * Effect handler (see snakes_effect.c) of the vorpal weapon.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern uint8_t GameMode;          /* $75B12 GM_* */
extern uint8_t  CriticalHit;  /* $77900 the attack roll was a critical hit */
extern __far char MsgIsBeheaded[];      /* $2666C */

#define CREATURE2_NO_HEAD   0x20        /* creature_flags2: cannot be beheaded */

/*
 * EffectVorpalWeapon   [$26624]
 * In combat a critical hit beheads the target, unless it has no head.
 */
void EffectVorpalWeapon(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Player *target;

    if (GameMode != GM_COMBAT || (uint8_t)removing || !CriticalHit)
        return;
    target = pl->turn->target;
    if (!(target->creature_flags2 & CREATURE2_NO_HEAD))
        KnockOut(target, STATUS_DEAD, (int32_t)MsgIsBeheaded);
}

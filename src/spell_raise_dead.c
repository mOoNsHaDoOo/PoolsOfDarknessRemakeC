/* spell_raise_dead.c - module m424c8 ($424C8-$42584) of the original program.
 *
 * Flame strike (6d8) and raise dead.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define STATUS_ANIMATED  1      /* Player.status: animated dead */

extern uint8_t AreaSpell;               /* $76C53 */

extern __far char NoMsgFlameStrike[];   /* $424FC "" */
extern __far char MsgIsRaised[];        /* $4257A */

/*
 * SpellFlameStrike   [$424c8]
 * Damage type 9.
 */
void SpellFlameStrike(void)
{
    AreaSpell = 1;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(6, 8), 9, (int32_t)NoMsgFlameStrike);
}

/*
 * SpellRaiseDead   [$424fe]
 * A dead (or animated) character with some constitution left, not a
 * monster of race 0, stands up with 1 hit point and one point of
 * constitution less.
 */
void SpellRaiseDead(void)
{
    Player *target = FirstSpellTarget;

    if ((target->status == STATUS_DEAD || target->status == STATUS_ANIMATED) &&
        target->ability[AB_CON].base != 0 && target->race != 0) {
        EffectAddSuppressed = 1;
        RemoveEffect(target, EF_POISONED, NULL);
        EffectAddSuppressed = 0;
        target->status = STATUS_OKAY;
        target->active = 1;
        target->ability[AB_CON].base--;
        RecomputeStat(target, AB_CON);
        target->hp = 1;
        PlayerMessage(target, (uint8_t *)MsgIsRaised, 10, 1);
    }
}

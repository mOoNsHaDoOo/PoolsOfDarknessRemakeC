/* spell_slow_poison.c - module m40cf0 ($40CF0-$40D80) of the original program.
 *
 * Slow poison: a poisoned target stands up again with at least 1 hit
 * point while the poison is slowed.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define STATUS_ANIMATED  1      /* Player.status: animated dead */

extern __far char MsgSlowPoisonAffected[]; /* $40D74 */

/*
 * SpellSlowPoison   [$40cf0]
 * Animated dead are not a target.  The slow poison effect lasts 10 turns.
 */
void SpellSlowPoison(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    if (target->status == STATUS_ANIMATED) {
        FirstSpellTarget = NULL;
        return;
    }
    if (FindEffect(target, EF_POISONED, (uint8_t *)&found)) {
        if (target->hp == 0)
            target->hp = 1;
        target->status = STATUS_OKAY;
        target->active = 1;
        ApplySpellToTargets(CastingSpell, 0xff, 1, 0, 0, (int32_t)MsgSlowPoisonAffected);
        AddEffect(target, EF_SLOW_POISON, 10, 0xff, 1);
    }
}

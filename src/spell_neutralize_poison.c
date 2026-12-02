/* spell_neutralize_poison.c - module m421bc ($421BC-$422E8) of the original program.
 *
 * Wand of magic missiles (2d4+2), cause serious wounds (2d8+1) and
 * neutralize poison.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define STATUS_ANIMATED  1      /* Player.status: animated dead */
#define EF_POISON_16  0x16      /* effect $16, removed with the poison */

extern __far char NoMsgWandMissiles[];  /* $421EC "" */
extern __far char NoMsgCauseSerious[];  /* $4221E "" */
extern __far char MsgIsUnpoisoned[];    /* $422CC */
extern __far char MsgPoisonUnaffected[]; /* $422DA */

/*
 * WandOfMagicMissiles   [$421bc]
 * Damage type 8.
 */
void WandOfMagicMissiles(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(2, 4) + 2, 8, (int32_t)NoMsgWandMissiles);
}

/*
 * SpellCauseSeriousWounds   [$421ee]
 * Damage type 8.
 */
void SpellCauseSeriousWounds(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(2, 8) + 1, 8, (int32_t)NoMsgCauseSerious);
}

/*
 * SpellNeutralizePoison   [$42220]
 * Animated dead are not a target.  A poisoned target (even dead of it)
 * gets up again with at least 1 hit point.
 */
void SpellNeutralizePoison(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    if (target->status == STATUS_ANIMATED) {
        FirstSpellTarget = NULL;
        return;
    }
    if (!FindEffect(target, EF_POISONED, (uint8_t *)&found)) {
        PlayerMessage(target, (uint8_t *)MsgPoisonUnaffected, 10, 1);
        return;
    }
    if (target->hp == 0)
        target->hp = 1;
    EffectAddSuppressed = 1;
    RemoveEffect(target, EF_POISONED, NULL);
    RemoveEffect(target, EF_POISON_16, NULL);
    RemoveEffect(target, EF_SLOW_POISON, NULL);
    EffectAddSuppressed = 0;
    PlayerMessage(target, (uint8_t *)MsgIsUnpoisoned, 10, 1);
    target->active = 1;
    target->status = STATUS_OKAY;
}

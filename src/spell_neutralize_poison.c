/* spell_neutralize_poison.c - module m421bc ($421BC-$422E8) of the original program.
 *
 * Wand of magic missiles (2d4+2), cause serious wounds (2d8+1) and
 * neutralize poison.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char NoMsgWandMissiles[];  /* $421EC "" */
extern __far char NoMsgCauseSerious[];  /* $4221E "" */
extern __far char MsgIsUnpoisoned[];    /* $422CC */
extern __far char MsgPoisonUnaffected[]; /* $422DA */

/*
 * WandOfMagicMissiles   [$421bc]
 * 2d4+2 damage of type 8 (DMG_MAGIC).
 */
void WandOfMagicMissiles(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(2, 4) + 2, 8, NoMsgWandMissiles);
}

/*
 * SpellCauseSeriousWounds   [$421ee]
 * 2d8+1 damage of type 8 (DMG_MAGIC).
 */
void SpellCauseSeriousWounds(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(2, 8) + 1, 8, NoMsgCauseSerious);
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
    if (!FindEffect(target, EF_POISONED, &found)) {
        PlayerMessage(target, MsgPoisonUnaffected, PANEL_MESSAGE_ROW, 1);
        return;
    }
    if (target->hp == 0)
        target->hp = 1;
    EffectAddSuppressed = 1;
    RemoveEffect(target, EF_POISONED, NULL);
    RemoveEffect(target, EF_POISON_DAMAGE, NULL);
    RemoveEffect(target, EF_SLOW_POISON, NULL);
    EffectAddSuppressed = 0;
    PlayerMessage(target, MsgIsUnpoisoned, PANEL_MESSAGE_ROW, 1);
    target->active = 1;
    target->status = STATUS_OKAY;
}

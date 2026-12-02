/* spell_cure_light.c - module m40606 ($40606-$40694) of the original program.
 *
 * Cure light wounds (1d8 hit points), cause light wounds (1d8 damage) and
 * the detection spells (the effect of the spell, without damage).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t SpellTargetCount;        /* $76C52 */

extern __far char NoMsgCauseLight[];    /* $40668 "" */
extern __far char MsgDetectAffected[];  /* $40688 */

/*
 * SpellCureLightWounds   [$40606]
 */
void SpellCureLightWounds(void)
{
    if (SpellTargetCount != 0 && HealPlayer(FirstSpellTarget, RollDice(1, 8), 0))
        ReportHealing(FirstSpellTarget);
}

/*
 * SpellCauseLightWounds   [$4063a]
 * Touch spell: 1d8 damage (damage type 8).
 */
void SpellCauseLightWounds(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(1, 8), 8, (int32_t)NoMsgCauseLight);
}

/*
 * SpellDetection   [$4066a]
 * Detect magic and the like: only the effect of the spell table.
 */
void SpellDetection(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgDetectAffected);
}

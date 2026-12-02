/* spell_cure_light_alt.c - module m42ee8 ($42EE8-$42F42) of the original program.
 *
 * Potion of invisibility and a second cure light wounds (1d8).  The
 * module ends with the first bytes of PotionOfExtraHealing (LAB_42F3C,
 * its real entry, kept in assembler).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t SpellTargetCount;        /* $76C52 */

extern __far char NoMsgPotionInvisibility[]; /* $42F06 "" */

/*
 * PotionOfInvisibility   [$42ee8]
 */
void PotionOfInvisibility(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)NoMsgPotionInvisibility);
}

/*
 * SpellCureLightWoundsAlt   [$42f08]
 */
void SpellCureLightWoundsAlt(void)
{
    if (SpellTargetCount != 0 && HealPlayer(FirstSpellTarget, RollDice(1, 8), 0))
        ReportHealing(FirstSpellTarget);
}

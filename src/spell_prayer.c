/* spell_prayer.c - module m41828 ($41828-$41876) of the original program.
 *
 * Prayer: the parameter of the effect is the side of the caster * $80 +
 * his level (the effect helps his side and hinders the other).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsPraying[];       /* $4186A */

/*
 * SpellPrayer   [$41828]
 * Gives the prayer effect to the targets with level = the caster's side
 * * $80 + his level, so that the effect knows which side it helps.
 */
void SpellPrayer(void)
{
    uint8_t level;

    /* the caster level first, then the side (the original order) */
    level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
    ApplySpellToTargets(CastingSpell, ((int8_t)CurrentPlayer->combat_side << 7) + level,
                        0, 0, 0, MsgIsPraying);
}

/* spell_spiritual_hammer.c - module m40e26 ($40E26-$40E84) of the original program.
 *
 * Spiritual hammer (the hammer is made by the effect handler) and
 * invisibility.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char NoMsgSpiritualHammer[];/* $40E56 "" */
extern __far char MsgIsInvisible[];     /* $40E76 */

/*
 * SpellSpiritualHammer   [$40e26]
 */
void SpellSpiritualHammer(void)
{
    ApplySpellToTargets(CastingSpell, 0, 1, 0, 0, (int32_t)NoMsgSpiritualHammer);
    CallEffectHandler(EF_CARRIES_SPIRITUAL_HAMMER, FirstSpellTarget, NULL, 0);
}

/*
 * SpellInvisibility   [$40e58]
 */
void SpellInvisibility(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgIsInvisible);
}

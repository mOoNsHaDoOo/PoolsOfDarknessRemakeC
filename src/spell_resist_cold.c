/* spell_resist_cold.c - module m406c0 ($406C0-$406F0) of the original program.
 *
 * Resist cold: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsColdResistant[]; /* $406DE */

/*
 * SpellResistCold   [$406c0]
 * Resist cold: the spell's effect on its targets.
 */
void SpellResistCold(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsColdResistant);
}

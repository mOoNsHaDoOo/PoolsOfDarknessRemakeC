/* spell_resist_fire.c - module m40c96 ($40C96-$40CC6) of the original program.
 *
 * Resist fire: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsFireResistant[]; /* $40CB4 */

/*
 * SpellResistFire   [$40c96]
 * Resist fire: the targets get the spell's effect.
 */
void SpellResistFire(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsFireResistant);
}

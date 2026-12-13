/* spell_inv_to_animals.c - module m426f6 ($426F6-$42722) of the original program.
 *
 * Invisibility to animals: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgInvisibleToAnimals[]; /* $42714 */

/*
 * SpellInvisibilityToAnimals   [$426f6]
 * Makes the targets invisible to animals.
 */
void SpellInvisibilityToAnimals(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgInvisibleToAnimals);
}

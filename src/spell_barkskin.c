/* spell_barkskin.c - module m42c50 ($42C50-$42C7C) of the original program.
 *
 * Barkskin: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsToughened[];     /* $42C6E */

/*
 * SpellBarkskin   [$42c50]
 * Gives the barkskin effect to the targets.
 */
void SpellBarkskin(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsToughened);
}

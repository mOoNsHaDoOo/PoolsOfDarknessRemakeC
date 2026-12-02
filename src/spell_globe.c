/* spell_globe.c - module m4355E ($4355E-$4358A) of the original program.
 *
 * The magic-user spell Globe of Invulnerability.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgGlobeProtected2[];   /* $4357C */

/*
 * SpellGlobeOfInvulnerability   [$4355e]
 * The effect of the spell (SpellTable) goes to every target.
 */
void SpellGlobeOfInvulnerability(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgGlobeProtected2);
}

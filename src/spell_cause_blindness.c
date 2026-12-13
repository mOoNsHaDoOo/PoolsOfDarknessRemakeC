/* spell_cause_blindness.c - module m4149e ($4149E-$414C6) of the original program.
 *
 * Cause blindness: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsBlind[];         /* $414BC */

/*
 * SpellCauseBlindness   [$4149e]
 * Blinds the targets (with the saving throw the spell allows, if any).
 */
void SpellCauseBlindness(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsBlind);
}

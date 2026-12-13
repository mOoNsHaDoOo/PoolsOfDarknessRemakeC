/* spell_silence.c - module m40cc6 ($40CC6-$40CF0) of the original program.
 *
 * Silence: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsSilenced[];      /* $40CE4 */

/*
 * SpellSilence   [$40cc6]
 * Silence: the spell's effect on its targets.
 */
void SpellSilence(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsSilenced);
}

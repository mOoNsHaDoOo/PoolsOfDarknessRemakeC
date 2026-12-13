/* spell_knock.c - module m40e84 ($40E84-$40EAE) of the original program.
 *
 * Knock: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgKnockKnock[];      /* $40EA2 */

/*
 * SpellKnock   [$40e84]
 * Knock: the spell's effect on the targets.
 */
void SpellKnock(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgKnockKnock);
}

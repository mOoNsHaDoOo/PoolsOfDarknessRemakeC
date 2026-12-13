/* spell_ray_enfeeblement.c - module m40f08 ($40F08-$40F32) of the original program.
 *
 * Ray of enfeeblement: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsWeakened2[];      /* $40F26 */

/*
 * SpellRayOfEnfeeblement   [$40f08]
 * Ray of enfeeblement: the targets are weakened unless they save.
 */
void SpellRayOfEnfeeblement(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsWeakened2);
}

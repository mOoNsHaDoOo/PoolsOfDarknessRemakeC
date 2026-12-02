/* spell_fire_touch.c - module m4397C ($4397C-$439AE) of the original program.
 *
 * The spell Fire Touch: the target's attacks burn.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgCoveredInFlame[];   /* $4399A */

/*
 * SpellFireTouch   [$4397c]
 */
void SpellFireTouch(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgCoveredInFlame);
}

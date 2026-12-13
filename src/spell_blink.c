/* spell_blink.c - module m4197a ($4197A-$419A4) of the original program.
 *
 * Blink: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsBlinking[];      /* $41998 */

/*
 * SpellBlink   [$4197a]
 * Blink: the targets get the spell's effect.
 */
void SpellBlink(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsBlinking);
}

/* spell_bestow_curse.c - module m4194a ($4194A-$4197A) of the original program.
 *
 * Bestow curse: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgHasBeenCursed[];   /* $41968 */

/*
 * SpellBestowCurse   [$4194a]
 * Bestow curse: the spell's effect on its targets.
 */
void SpellBestowCurse(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgHasBeenCursed);
}

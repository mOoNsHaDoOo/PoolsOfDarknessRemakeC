/* spell_cure_blindness.c - module m4146e ($4146E-$4149E) of the original program.
 *
 * Cure blindness.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgCanSee[];          /* $41496 */

/*
 * SpellCureBlindness   [$4146e]
 * Cures the blindness of the first target and, if it was blind, says so.
 */
void SpellCureBlindness(void)
{
    if (CureEffect(FirstSpellTarget, EF_BLIND))
        ShowCombatHit(FirstSpellTarget, 1, MsgCanSee);
}

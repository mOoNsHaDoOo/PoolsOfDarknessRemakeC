/* spell_faerie_fire.c - module m426d8 ($426D8-$426F6) of the original program.
 *
 * Faerie fire: the targets are highlighted, saving throw without
 * modifier.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsHighlighted[];   /* $426E6 */

/*
 * SpellFaerieFire   [$426d8]
 * Faerie fire: the targets are highlighted unless they save (no
 * modifier).
 */
void SpellFaerieFire(void)
{
    AffectSpellTargets(0, MsgIsHighlighted);
}

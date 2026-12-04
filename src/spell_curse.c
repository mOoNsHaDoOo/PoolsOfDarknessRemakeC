/* spell_curse.c - module m405DA ($405DA-$40606) of the original program.
 *
 * The Curse spell: the opposite side of the caster's (IsPartySide of the
 * caster is the side number of his enemies).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtCurseIsEffect[];   /* $40600 "is %s" */

/*
 * SpellCurse   [$405da]
 */
void SpellCurse(void)
{
    char *message;

    message = FormatText(FmtCurseIsEffect, EffectNames[EF_CURSED]);
    ApplySpellToSide(IsPartySide(CurrentPlayer), message);
}

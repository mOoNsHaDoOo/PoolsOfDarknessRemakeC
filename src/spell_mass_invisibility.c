/* spell_mass_invisibility.c - module m43768 ($43768-$43802) of the original program.
 *
 * The magic-user spell Mass Invisibility.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char MsgIsEffect[];         /* $437FC format: verb and %s, the name of the effect */

/*
 * SpellMassInvisibility   [$43768]
 * Only the caster's side becomes invisible, and in combat only the
 * members with no enemy next to them.
 */
void SpellMassInvisibility(void)
{
    uint8_t i;
    struct Player *target;
    char *text;

    AreaSpell = 1;
    for (i = 1; i <= SpellTargetCount; i++) {
        target = SpellTargets[i];
        if (target->combat_side != CurrentPlayer->combat_side ||
            (GameMode == GM_COMBAT && CombatantsNear(SpellTargets[i], 1, 0)))
            SpellTargets[i] = NULL;
    }
    text = FormatText(MsgIsEffect, EffectNames[EF_INVISIBLE_SPELL]);
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, text);
}

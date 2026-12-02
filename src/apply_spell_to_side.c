/* apply_spell_to_side.c - module m40522 ($40522-$405DA) of the original
 * program.
 *
 * Spells that affect a whole side of the combat (bless, curse): the
 * targets chosen are filtered by side before the effect is applied.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_BLESS  1

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 the spell has several targets */
extern uint8_t GameMode;                /* $75B12 */

extern __far char FmtBlessIsEffect[];   /* $405D4 "is %s" */

/*
 * SpellNoEffect   [$40522]
 * An empty function; nothing calls it.
 */
void SpellNoEffect(void)
{
}

/*
 * ApplySpellToSide   [$40524]
 * Keeps only the targets of the given side (combat_side): in combat,
 * bless does not reach a member with enemies close to him.  Then the
 * spell is applied to the targets left, with the given message.
 */
void ApplySpellToSide(int16_t side, int32_t message)
{
    uint8_t i;
    Player *target;

    AreaSpell = 1;
    for (i = 1; i <= SpellTargetCount; i++) {
        target = SpellTargets[i];
        if (target->combat_side != (uint8_t)side ||
            (CastingSpell == SPELL_BLESS && GameMode == GM_COMBAT &&
             CombatantsNear(SpellTargets[i], 1, 0) != 0))
            SpellTargets[i] = NULL;
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, message);
}

/*
 * SpellBless   [$405b0]
 * Bless: the caster's side.
 */
void SpellBless(void)
{
    int32_t message;

    message = FormatText((int32_t)FmtBlessIsEffect, (int32_t)EffectNames[EF_BLESSED]);
    ApplySpellToSide((int8_t)CurrentPlayer->combat_side, message);
}

/* spell_power_word_stun.c - module m43802 ($43802-$4397C) of the original program.
 *
 * The magic-user spell Power Word, Stun: no saving throw; the fewer hit
 * points the target has, the longer he stays stunned.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsStunned[];        /* $43976 verb + effect name */

/* rounds of stun for a target with hp hit points */
static uint8_t stun_rounds(uint8_t hp)
{
#ifndef POD_FIX_BUGS
    if (hp == 0 || hp == 25)     /* sic: 25 is missing from the original table */
        return 0;
#endif
    if (hp <= 30)
        return (uint8_t)RollDice(4, 4);
    if (hp <= 60)
        return (uint8_t)RollDice(2, 4);
    if (hp <= 90)
        return (uint8_t)RollDice(1, 4);
    return 0;
}

/*
 * SpellPowerWordStun   [$43802]
 * Rounds: 4d4 up to 30 hit points, 2d4 up to 60, 1d4 up to 90.  A target
 * with more (or with 0 or 25) still gets the effect, with duration 0:
 * for ExpireEffects that is a permanent effect, so instead of no stun it
 * is stunned for good (sic).
 */
void SpellPowerWordStun(void)
{
    struct Player *target;
    struct SpellInfo *spell = &SpellTable[SP_POWER_WORD_STUN];
    uint8_t rounds;
    uint8_t level;
    char *text;

    AreaSpell = 1;
    target = FirstSpellTarget;
    rounds = stun_rounds(target->hp);
#ifdef POD_FIX_BUGS
    if (rounds == 0)            /* fix: over 90 hit points, no stun (not a permanent one) */
        return;
#endif
    text = FormatText(MsgIsStunned, EffectNames[EF_STUNNED]);
    level = (uint8_t)SpellCasterLevel(SP_POWER_WORD_STUN, 1);
    ApplySpellEffect(target, spell->effect, rounds, level, 0, (int8_t)spell->save_kind, 0, text);
}

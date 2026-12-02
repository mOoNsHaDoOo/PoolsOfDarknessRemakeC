/* spell_power_word_stun.c - module m43802 ($43802-$4397C) of the original program.
 *
 * The magic-user spell Power Word, Stun: no saving throw; the fewer hit
 * points the target has, the longer he stays stunned.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_POWER_WORD_STUN  0x75

extern uint8_t AreaSpell;

extern __far char MsgIsStunned[];        /* $43976 "is <effect name>" format */

/* rounds of stun for a target with hp hit points */
static uint8_t stun_rounds(uint8_t hp)
{
    if (hp == 0 || hp == 25)     /* sic: 25 is missing from the original table */
        return 0;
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
 * Rounds: 4d4 up to 30 hit points, 2d4 up to 60, 1d4 up to 90; a target
 * with more is not stunned (the effect is added with duration 0).
 */
void SpellPowerWordStun(void)
{
    struct Player *target;
    struct SpellInfo *spell = &SpellTable[SPELL_POWER_WORD_STUN];
    uint8_t rounds;
    uint8_t level;
    uint8_t *text;

    AreaSpell = 1;
    target = FirstSpellTarget;
    rounds = stun_rounds(target->hp);
    text = (uint8_t *)FormatText((int32_t)MsgIsStunned, EffectNames[EF_STUNNED]);
    level = (uint8_t)SpellCasterLevel(SPELL_POWER_WORD_STUN, 1);
    ApplySpellEffect(target, spell->effect, rounds, level, 0, (int8_t)spell->save_kind, 0, text);
}

/* spell_power_word_blind.c - module m43C02 ($43C02-$43CEA) of the original program.
 *
 * The magic-user spell Power Word, Blind: blinds targets with up to 100
 * hit points in all.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define MAX_TOTAL_HP   100

extern uint8_t AreaSpell;
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */

extern __far char MsgIsBlinded[];        /* $43CDE */

/*
 * SpellPowerWordBlind   [$43c02]
 * Targets are taken in order while the maximum hit points of those
 * blinded stay within 100.  The original first adds up the hit points
 * and rolls 1d4 (+1, times 10 under 51 hit points) for a duration it then
 * does not use: the effect lasts the spell's normal duration.
 */
void SpellPowerWordBlind(void)
{
    struct Player *target;
    uint8_t i;
    uint8_t total;

    AreaSpell = 1;
    for (i = 1, total = 0; i <= SpellTargetCount && total <= MAX_TOTAL_HP; i++) {
        target = SpellTargets[i];
        if (target->hp_max <= MAX_TOTAL_HP && target->hp_max + total <= MAX_TOTAL_HP)
            total += target->hp_max;
    }
    RollDice(1, 4);                      /* unused duration (see above) */

    for (i = 1, total = 0; i <= SpellTargetCount && total <= MAX_TOTAL_HP; i++) {
        target = SpellTargets[i];
        if (target->hp_max <= MAX_TOTAL_HP && target->hp_max + total <= MAX_TOTAL_HP) {
            total += target->hp_max;
            ApplySpellEffect(target, EF_BLIND, SpellDuration(CastingSpell), 0, 0, 0, 0,
                             (uint8_t *)MsgIsBlinded);
        }
    }
}

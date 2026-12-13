/* potion_of_frost.c - module m41ff4 ($41FF4-$420AE) of the original program.
 *
 * Cure serious wounds (2d8+1) and the potion of frost giant strength
 * (strength 21 for 1d4 * 10 + 40 rounds).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define FROST_GIANT_STRENGTH  21


extern __far char MsgFrostStronger[];   /* $420A2 */

/*
 * SpellCureSeriousWounds   [$41ff4]
 * Heals the first target 2d8 + 1 hit points and tells it.
 */
void SpellCureSeriousWounds(void)
{
    if (SpellTargetCount != 0 && HealPlayer(FirstSpellTarget, RollDice(2, 8) + 1, 0))
        ReportHealing(FirstSpellTarget);
}

/*
 * PotionOfFrost   [$4202a]
 * The effect is added even when the strength does not rise.
 */
void PotionOfFrost(void)
{
    uint8_t param;            /* parameter of the effect, from StrengthRaises */

    if (StrengthRaises(FirstSpellTarget, FROST_GIANT_STRENGTH, 0, &param))
        PlayerMessage(FirstSpellTarget, MsgFrostStronger, PANEL_MESSAGE_ROW, 1);
    AddEffect(FirstSpellTarget, EF_GIANT_STRENGTH, RollDice(1, 4) * 10 + 40, param, 1);
    RecomputeStat(FirstSpellTarget, AB_STR);
}

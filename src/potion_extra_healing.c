/* potion_extra_healing.c - module m42f42 ($42F42-$42F7E) of the original
 * program.
 *
 * Potion of extra healing.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 *
 * As for the potion of healing, the function really starts at $42F3C, six
 * bytes before this module (label LAB_42F3C at the end of module m42EE8,
 * the address the spell handler table holds); here it is whole.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgPotionExtraHealed[];   /* $42F74 */

/*
 * PotionOfExtraHealing   [$42f42]
 * Heals 2d4+2 hit points: the same as the potion of healing (sic).
 */
void PotionOfExtraHealing(void)
{
#ifdef POD_FIX_BUGS
    /* fix: 3d8+3 (6-27, the AD&D extra-healing potion) instead of 2d4+2 */
    if (HealPlayer(FirstSpellTarget, RollDice(3, 8) + 3, 0))
#else
    if (HealPlayer(FirstSpellTarget, RollDice(HEAL_DICE, HEAL_SIDES) + HEAL_BONUS, 0))
#endif
        ShowCombatHit(FirstSpellTarget, 1, MsgPotionExtraHealed);
}

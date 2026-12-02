/* potion_of_healing.c - module m420f8 ($420F8-$42134) of the original program.
 *
 * Potion of healing.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 *
 * The function really starts at $420F2, six bytes before this module: its
 * first two pushes lie at the end of module m420AE (label LAB_420F2, the
 * address the spell handler table holds); the disassembly starts the
 * function at $420F8.  Here it is whole; the six bytes left in m420AE are
 * no longer used.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgPotionHealed[];    /* $4212A */

#define HEAL_DICE     2
#define HEAL_SIDES    4
#define HEAL_BONUS    2

/*
 * PotionOfHealing   [$420f8]
 * Heals 2d4+2 hit points.
 */
void PotionOfHealing(void)
{
    if (HealPlayer(FirstSpellTarget, RollDice(HEAL_DICE, HEAL_SIDES) + HEAL_BONUS, 0))
        ShowCombatHit(FirstSpellTarget, 1, (uint8_t *)MsgPotionHealed);
}

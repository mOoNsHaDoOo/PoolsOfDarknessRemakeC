/* spell_hold_animal.c - module m43264 ($43264-$432AC) of the original program.
 *
 * The druid spell Hold Animal: the fewer the animals targeted, the harder
 * the saving throw.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t SpellTargetCount;           /* $76C52 targets chosen for the spell */
extern __far char MsgIsHeld2[];           /* $432A4 */

/*
 * SpellHoldAnimal   [$43264]
 * Saving throw modifier: -4 for one animal, -2 for two, -1 for three,
 * none for more.
 */
void SpellHoldAnimal(void)
{
    int8_t save_modifier;

    switch (SpellTargetCount) {
    case 1:  save_modifier = -4; break;
    case 2:  save_modifier = -2; break;
    case 3:  save_modifier = -1; break;
    default: save_modifier = 0;  break;
    }
    AffectSpellTargets(save_modifier, (int32_t)MsgIsHeld2);
}

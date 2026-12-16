/* spell_prot_from_fire.c - module m432AC ($432AC-$4334C) of the original program.
 *
 * The druid spell Protection from Fire.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgIsProtected2[];      /* $43332 */
extern __far char MsgIsProtected22[];     /* $4333F, same text */

/*
 * SpellProtectionFromFire   [$432ac]
 * A target with ranger levels (CL_RANGER) gets the permanent druid fire
 * resistance, whose parameter is the caster's level (uncapped); anybody
 * else gets the spell's fire resistance for the spell's duration, with
 * the target's ranger level (always 0 there) as parameter.
 */
void SpellProtectionFromFire(void)
{
    struct Player *target = FirstSpellTarget;
    uint8_t param;
    int16_t duration;

    if (target == NULL)
        return;
    if ((uint8_t)ClassLevel(target, CL_RANGER) != 0) {
        param = (uint8_t)SpellCasterLevel(SP_PROT_FROM_FIRE, 0);
        ApplySpellEffect(target, EF_RESIST_FIRE_DRUID, 0, param, 0, 0, 0,
                         MsgIsProtected2);
    } else {
        param = (uint8_t)ClassLevel(target, CL_RANGER);
        duration = SpellDuration(SP_PROT_FROM_FIRE);
        ApplySpellEffect(target, EF_FIRE_RESISTANT_SPELL, duration, param, 0, 0, 0,
                         MsgIsProtected22);
    }
}

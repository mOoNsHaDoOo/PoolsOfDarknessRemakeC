/* spell_prot_from_fire.c - module m432AC ($432AC-$4334C) of the original program.
 *
 * The druid spell Protection from Fire.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_PROT_FROM_FIRE  0x6d

extern __far char MsgIsProtected2[];      /* $43332 */
extern __far char MsgIsProtected22[];     /* $4333F, same text */

/*
 * SpellProtectionFromFire   [$432ac]
 * A ranger (class level 4) gets the permanent druid fire resistance,
 * whose strength is the caster's level; anybody else gets the spell
 * resistance for the spell's duration (with the target's ranger level,
 * i.e. 0, as parameter).
 */
void SpellProtectionFromFire(void)
{
    struct Player *target = FirstSpellTarget;
    uint8_t param;
    int16_t duration;

    if (target == NULL)
        return;
    if ((uint8_t)ClassLevel(target, CL_RANGER) != 0) {
        param = (uint8_t)SpellCasterLevel(SPELL_PROT_FROM_FIRE, 0);
        ApplySpellEffect(target, EF_RESIST_FIRE_DRUID, 0, param, 0, 0, 0,
                         (uint8_t *)MsgIsProtected2);
    } else {
        param = (uint8_t)ClassLevel(target, CL_RANGER);
        duration = SpellDuration(SPELL_PROT_FROM_FIRE);
        ApplySpellEffect(target, EF_FIRE_RESISTANT_SPELL, duration, param, 0, 0, 0,
                         (uint8_t *)MsgIsProtected22);
    }
}

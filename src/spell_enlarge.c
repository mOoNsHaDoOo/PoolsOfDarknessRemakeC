/* spell_enlarge.c - module m407fa ($407FA-$40964) of the original program.
 *
 * Enlarge: the strength of the target rises with the level of the caster.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t SpellWorkA, SpellWorkB;  /* $77B7A/B work bytes of the spells */
#define EnlargeStrength     SpellWorkA
#define EnlargeExcStrength  SpellWorkB

extern __far char MsgIsStronger[];      /* $4094A */
extern __far char MsgEnlargeUnaffected[];/* $40956 */

/*
 * SpellEnlarge   [$407fa]
 * Strength 18 with exceptional strength 00, 01, 51, 76, 91, 100 for
 * caster levels 1..6, then 19, 20, 21 for levels 7..9 and 22 beyond (and
 * for level 0).  StrengthRaises tells whether that is more than the
 * target has; the globes of invulnerability protect from the spell.
 */
void SpellEnlarge(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;
    uint8_t param;            /* parameter of the effect, from StrengthRaises */

    EnlargeStrength = 18;
    EnlargeExcStrength = 0;
    switch ((uint8_t)SpellCasterLevel(CastingSpell, 0)) {
    case 1: EnlargeExcStrength = 0;   break;
    case 2: EnlargeExcStrength = 1;   break;
    case 3: EnlargeExcStrength = 51;  break;
    case 4: EnlargeExcStrength = 76;  break;
    case 5: EnlargeExcStrength = 91;  break;
    case 6: EnlargeExcStrength = 100; break;
    case 7: EnlargeStrength = 19;     break;
    case 8: EnlargeStrength = 20;     break;
    case 9: EnlargeStrength = 21;     break;
    default: EnlargeStrength = 22;    break;
    }
    if (!StrengthRaises(target, EnlargeStrength, EnlargeExcStrength, &param) ||
        FindEffect(target, EF_WITHIN_GLOBE_OF_INVULNERABILITY, (uint8_t *)&found) ||
        FindEffect(target, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY, (uint8_t *)&found)) {
        PlayerMessage(target, (uint8_t *)MsgEnlargeUnaffected, 10, 1);
        return;
    }
    PlayerMessage(target, (uint8_t *)MsgIsStronger, 10, 1);
    AddEffect(target, EF_ENLARGED, SpellDuration(CastingSpell), param, 1);
    RecomputeStat(target, AB_STR);
}

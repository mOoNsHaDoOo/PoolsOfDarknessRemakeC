/* effect_fire_heals.c - module m2584c ($2584C-$25920) of the original program.
 *
 * Effect handlers (see snakes_effect.c): the magical stone and the
 * creature that magical fire heals (a golem).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */

extern __far char MsgIsHealed2[];       /* $2590E */
extern __far char FmtIsSlowed[];        /* $25919 "is <effect name>" */

#define DMG_FIRE         0x01
#define DMG_ELECTRICITY  0x04
#define DMG_MAGIC        0x08

/*
 * EffectMagicalStone   [$2584c]
 * +1 to the saving throws.
 */
void EffectMagicalStone(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        SaveRollValue++;
}

/*
 * EffectFireHeals   [$2585a]
 * Nothing hurts the creature: magical fire heals it by the damage (up
 * to its maximum), electricity slows it for 3 rounds.
 */
void EffectFireHeals(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint16_t healed;

    if ((DamageType & DMG_FIRE) && (DamageType & DMG_MAGIC)) {
        PlayerMessage(pl, (uint8_t *)MsgIsHealed2, 10, 1);
        healed = pl->hp + DamageAmount;
        if (pl->hp_max < healed)
            pl->hp = pl->hp_max;
        else
            pl->hp = (uint8_t)healed;
        CancelIncomingEffect(0);
    } else if (DamageType & DMG_ELECTRICITY) {
        AddEffect(pl, EF_SLOWED, 3, 0xff, 0);
        PlayerMessage(pl, (uint8_t *)FormatText((int32_t)FmtIsSlowed, EffectNames[EF_SLOWED]), 10, 1);
        CancelIncomingEffect(0);
    } else {
        CancelIncomingEffect(0);
    }
}

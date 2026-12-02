/* effects_halve_damage.c - module m25920 ($25920-$259D0) of the original program.
 *
 * Effect handlers (see snakes_effect.c) of creatures that weak weapons
 * hurt only half, and of one slain by a special weapon.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */

extern __far char MsgIsSlain[];         /* $259C6 */

#define ITEM_TYPE_SLAYER    0x4a        /* the item type that slays the creature */

/*
 * EffectHalveDamageBelowPlus3   [$25920]
 * A weapon below +3 does half damage.
 */
void EffectHalveDamageBelowPlus3(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *weapon = CurrentWeaponItem(CurrentPlayer);

    if (weapon != NULL && weapon->bonus < 3)
        DamageAmount /= 2;
}

/*
 * EffectHalveDamageBelowPlus4   [$25958]
 * A weapon below +4 does half damage.
 */
void EffectHalveDamageBelowPlus4(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *weapon = CurrentWeaponItem(CurrentPlayer);

    if (weapon != NULL && weapon->bonus < 4)
        DamageAmount /= 2;
}

/*
 * EffectSlainByItemType4A   [$25990]
 * A hit by an item of type $4A kills the creature at once.
 */
void EffectSlainByItemType4A(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *weapon = CurrentWeaponItem(CurrentPlayer);

    if (weapon != NULL && weapon->type == ITEM_TYPE_SLAYER)
        KnockOut(pl, STATUS_DEAD, (int32_t)MsgIsSlain);
}

/* cloud_coughing.c - module m2471a ($2471A-$247B8) of the original program.
 *
 * Effect handlers (see snakes_effect.c): weakness, coughing in a cloud.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint8_t GameMode;          /* $75B12 GM_* */

extern __far char MsgIsCoughing[];      /* $247AC */

/*
 * WeakenedEffect   [$2471a]
 * The damage of the attack is cut by a quarter.
 */
void WeakenedEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        DamageAmount -= DamageAmount / 4;
}

/*
 * CloudCoughing   [$24730]
 * A creature coughing in a cloud cannot cast or use items and its armour
 * class is 2 worse (in combat only).
 */
void CloudCoughing(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL || GameMode != GM_COMBAT)
        return;
    if (pl->turn->can_use_items)
        PlayerMessage(pl, (uint8_t *)MsgIsCoughing, 10, 1);
    pl->turn->can_use_items = 0;
    pl->turn->can_cast = 0;
    RecalcStats(pl);
    pl->armor_class -= 2;
    pl->armor_class_rear -= 2;
    if (pl == CurrentPlayer)
        ShowCombatantPanel(pl);
}

/* intellect_drain.c - module m253be ($253BE-$25514) of the original program.
 *
 * Effect handlers (see snakes_effect.c): creatures hurt only half by some
 * kinds of weapons, and the attack that drains the mind.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint8_t GameMode;          /* $75B12 GM_* */
extern struct ItemType *ItemTypes;      /* $76968 table of the item types */

extern __far char MsgLosesIntellect[];  /* $254F6 */
extern __far char MsgLostASpell3[];      /* $25506 */

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* selected, not memorized yet */
#define DAMAGE_KIND_HALVED_80   0x80    /* ItemType.damage_kind bit */

/*
 * EffectHalveDamageKindLow   [$253be]
 * Weapons of damage kind 0 or 1 do half damage.
 */
void EffectHalveDamageKindLow(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *weapon = CurrentWeaponItem(CurrentPlayer);

    if (weapon != NULL && ItemTypes[weapon->type].damage_kind <= 1)
        DamageAmount /= 2;
}

/*
 * EffectHalveDamageKind80   [$25402]
 * Weapons with bit 7 of the damage kind do half damage.
 */
void EffectHalveDamageKind80(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *weapon = CurrentWeaponItem(CurrentPlayer);

    if (weapon != NULL && (ItemTypes[weapon->type].damage_kind & DAMAGE_KIND_HALVED_80))
        DamageAmount /= 2;
}

/*
 * IntellectDrain   [$25442]
 * Intelligence and wisdom drop to 3: in combat the creature cannot cast
 * and loses the spell it was preparing; the spells selected for
 * memorizing are forgotten.
 */
void IntellectDrain(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t i;

    if (pl->turn == NULL || (uint8_t)removing)
        return;
    pl->ability[AB_INT].current = 3;
    pl->ability[AB_WIS].current = 3;
    PlayerMessage(pl, (uint8_t *)MsgLosesIntellect, 10, 1);
    if (GameMode == GM_COMBAT) {
        pl->turn->can_cast = 0;
        if (pl->turn->spell != 0) {
            PlayerMessage(pl, (uint8_t *)MsgLostASpell3, 12, 1);
            MarkSpellCast(pl, pl->turn->spell);
            pl->turn->spell = 0;
        }
    }
    for (i = 0; i <= MEMORIZED_SIZE - 1; i++) {
        if (pl->memorized[i] & SPELL_SELECTED)
            pl->memorized[i] = 0;
    }
}

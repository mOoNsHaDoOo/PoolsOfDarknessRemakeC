/* berserk_effect.c - module m25684 ($25684-$2584C) of the original program.
 *
 * Effect handlers (see snakes_effect.c): faerie fire, immunity to dragon
 * breath and to disease, magical boots, slaying weapons, berserk rage.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgGoesBerserk2[];    /* $2583E */

#define CREATURE2_SLAYABLE  0x01        /* creature_flags2: the slayer weapon's foe */

/*
 * EffectMagicallyHighlighted   [$25684]
 * The outlined creature is 2 easier to hit.
 */
void EffectMagicallyHighlighted(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    pl->armor_class -= 2;
    pl->armor_class_rear -= 2;
}

/*
 * EffectImmuneDragonBreath   [$256b4]
 * Cancels the damage and effect of an incoming breath attack (DMG_BREATH).
 */
void EffectImmuneDragonBreath(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (DamageType & DMG_BREATH)
        CancelIncomingEffect(0);
}

/*
 * EffectMagicalBootsSpeed   [$256d2]
 * Doubles the movement.
 */
void EffectMagicalBootsSpeed(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        MovementRate *= 2;
}

/*
 * EffectSlayerDamage   [$256e4]
 * Against its kind of foe the weapon hits at +1 and does 6d6 plus the
 * strength bonus.
 */
void EffectSlayerDamage(struct Player *pl, struct Effect *ef, int16_t removing)
{
    int16_t damage;

    if (pl->turn == NULL || (uint8_t)removing)
        return;
    ActionTarget = pl->turn->target;
    if (ActionTarget->creature_flags2 & CREATURE2_SLAYABLE) {
        damage = RollDamageDice(6, 6);
        DamageAmount = damage + StrengthDamageBonus(pl);
        HitRollValue++;
    }
}

/*
 * EffectImmuneDisease   [$25742]
 * Cancels an incoming disease effect.
 */
void EffectImmuneDisease(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        CancelIncomingEffect(EF_DISEASED);
}

/*
 * BerserkEffect   [$25756]
 * The berserk creature is computer controlled; in combat it attacks the
 * nearest creature, whatever its side (it takes the side opposite to
 * that creature's).  On removal a charmed control goes back to the
 * player and the creature returns to the party side.
 */
void BerserkEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t size;
    int8_t y, x;

    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing) {
        if (pl->control == CONTROL_CHARMED) {
            pl->control = 0;
            pl->auto_control = 0;
        }
        pl->combat_side = SIDE_PARTY;
        return;
    }

    pl->auto_control = 1;
    if (!(pl->control & CONTROL_NPC) || pl->control == CONTROL_CHARMED)
        pl->control = CONTROL_CHARMED;
    else
        pl->control = CONTROL_CHARMED_NPC;
    if (GameMode != GM_COMBAT)
        return;

    pl->turn->target = NULL;
    size = CombatantSize(pl);
    y = CombatantY(pl);
    x = CombatantX(pl);
    FindInArea(x, y, 0xff, 0xff, size);
    pl->turn->target = COMBATANT(FoundCombatant);
    pl->turn->can_cast = 0;
    pl->combat_side = pl->turn->target->combat_side ^ 1;
    PlayerMessage(pl, MsgGoesBerserk2, PANEL_MESSAGE_ROW, 1);
}

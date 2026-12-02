/* berserk_effect.c - module m25684 ($25684-$2584C) of the original program.
 *
 * Effect handlers (see snakes_effect.c): faerie fire, immunity to dragon
 * breath and to disease, magical boots, slaying weapons, berserk rage.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t MovementRate;      /* $7791C movement of the creature this round */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t GameMode;          /* $75B12 GM_* */
extern struct Player *Combatants[];     /* $75E2A every creature in the combat */
extern uint8_t  FoundCombatant;  /* $76C58 combatant index of the first creature FindInArea found */
extern __far char MsgGoesBerserk2[];    /* $2583E */

#define DMG_DRAGON_BREATH   0x20
#define CREATURE2_SLAYABLE  0x01        /* creature_flags2: the slayer weapon's foe */

#define CONTROL_NPC         0x80        /* Player.control: not a player character */
#define CONTROL_CHARMED     0xb3
#define CONTROL_BERSERK_NPC 0xb2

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
 */
void EffectImmuneDragonBreath(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (DamageType & DMG_DRAGON_BREATH)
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
        pl->combat_side = 0;
        return;
    }

    pl->auto_control = 1;
    if (!(pl->control & CONTROL_NPC) || pl->control == CONTROL_CHARMED)
        pl->control = CONTROL_CHARMED;
    else
        pl->control = CONTROL_BERSERK_NPC;
    if (GameMode != GM_COMBAT)
        return;

    pl->turn->target = NULL;
    size = CombatantSize(pl);
    y = CombatantY(pl);
    x = CombatantX(pl);
    FindInArea(x, y, 0xff, 0xff, size);
    pl->turn->target = Combatants[FoundCombatant];
    pl->turn->can_cast = 0;
    pl->combat_side = pl->turn->target->combat_side ^ 1;
    PlayerMessage(pl, (uint8_t *)MsgGoesBerserk2, 10, 1);
}

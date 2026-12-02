/* effects_charm.c - module m26128 ($26128-$26432) of the original program.
 *
 * Effect handlers (see snakes_effect.c) of monster and item powers: level
 * draining hits, fire damage, the ranger's bonus against giants, stun,
 * charm, the paladin's cures, the end of fear, a shield that zaps the
 * attackers.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t GameMode;          /* $75B12 GM_* */
extern struct Player *Combatants[];     /* $75E2A every creature in the combat */
extern uint8_t  FoundCombatant;  /* $76C58 combatant index of the first creature FindInArea found */
extern __far char MsgGetsZapped[];      /* $26426 */

#define DMG_FIRE            0x01
#define DMG_MAGIC           0x08
#define DMG_MAGIC_FIRE      (DMG_FIRE | DMG_MAGIC)
#define DAMAGE_HALF_ON_SAVE 2           /* DamagePlayer: half damage if saved */
#define SAVE_VS_SPELL       4
#define CREATURE_GIANT      0x08        /* creature_flags */

#define CONTROL_NPC         0x80        /* Player.control: not a player character */
#define CONTROL_CHARMED     0xb3
#define CONTROL_CHARMED_NPC 0xb2

/* the target of the creature's attack takes n d6 of magical fire (half
 * if it saves against spells); in combat only */
static void fire_damage(struct Player *pl, int16_t dice)
{
    struct Player *target;
    int8_t saved;
    int16_t damage;

    if (GameMode != GM_COMBAT)
        return;
    target = pl->turn->target;
    if (target == NULL)
        return;
    DamageType = DMG_MAGIC_FIRE;
    saved = SavingThrow(target, SAVE_VS_SPELL, 0);
    damage = RollDamageDice(dice, 6);
    DamagePlayer(target, damage, DAMAGE_HALF_ON_SAVE, saved);
}

/*
 * EffectDrainOneLevel   [$26128]
 * In combat the target of the creature's attack loses a level.
 */
void EffectDrainOneLevel(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (GameMode == GM_COMBAT)
        DrainLevels(pl->turn->target, 1);
}

/*
 * EffectDrainTwoLevels   [$26148]
 */
void EffectDrainTwoLevels(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (GameMode == GM_COMBAT)
        DrainLevels(pl->turn->target, 2);
}

/*
 * EffectNeedsPlus1Weapon   [$26168]
 */
void EffectNeedsPlus1Weapon(void)
{
    EffectNeedsMagicWeapon(1);
}

/*
 * EffectFireDamage4d6   [$26174]
 */
void EffectFireDamage4d6(struct Player *pl, struct Effect *ef, int16_t removing)
{
    fire_damage(pl, 4);
}

/*
 * EffectRangerGiantDamage   [$261cc]
 * In melee against a giant the ranger adds his level to the damage.
 */
void EffectRangerGiantDamage(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    ActionTarget = pl->turn->target;
    if ((uint8_t)CombatantDistance(pl, ActionTarget) > 1)
        return;
    if (ActionTarget->creature_flags & CREATURE_GIANT)
        DamageAmount += (uint8_t)ClassLevel(pl, CL_RANGER);
}

/*
 * EffectStunned   [$26224]
 * The stunned creature loses its turn.
 */
void EffectStunned(struct Player *pl, struct Effect *ef, int16_t removing)
{
    ResetCombatTurn(pl);
}

/*
 * CharmEffect   [$26230]
 * The charmed creature is computer controlled and attacks the nearest
 * creature (taking the side opposite to it); on removal it goes back to
 * the side kept in the effect parameter.
 */
void CharmEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t size;
    int8_t y, x;

    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing) {
        if (pl->control == CONTROL_CHARMED)
            pl->control = 0;
        pl->combat_side = ef->param;
        return;
    }
    pl->auto_control = 1;
    if (!(pl->control & CONTROL_NPC) || pl->control == CONTROL_CHARMED)
        pl->control = CONTROL_CHARMED;
    else
        pl->control = CONTROL_CHARMED_NPC;
    pl->turn->target = NULL;
    size = CombatantSize(pl);
    y = CombatantY(pl);
    x = CombatantX(pl);
    FindInArea(x, y, 0xff, 0xff, size);
    pl->turn->target = Combatants[FoundCombatant];
    pl->combat_side = pl->turn->target->combat_side ^ 1;
}

/*
 * EffectFireDamage2d6   [$262f6]
 */
void EffectFireDamage2d6(struct Player *pl, struct Effect *ef, int16_t removing)
{
    fire_damage(pl, 2);
}

/*
 * EffectPaladinCureUses   [$2634e]
 * When it runs out (a day) the paladin gets back his cures of disease:
 * one plus one per 5 levels.
 */
void EffectPaladinCureUses(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        pl->cure_disease_uses = (uint8_t)ClassLevel(pl, CL_PALADIN) / 5 + 1;
}

/*
 * EffectFrightenedEnd   [$2637e]
 * At the end of the fear the creature stops fleeing and a charmed
 * control goes back to the player.
 */
void EffectFrightenedEnd(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing) {
        if (pl->control == CONTROL_CHARMED) {
            pl->control = 0;
            pl->auto_control = 0;
        }
        pl->turn->forced_flee = 0;
    }
}

/*
 * EffectZapAttackers   [$263b2]
 * An adjacent attacker (CurrentPlayer) takes twice the damage it does,
 * as magic; the damage of its attack is not changed.  When the doubled
 * damage is not positive it stays doubled (sic).
 */
void EffectZapAttackers(struct Player *pl, struct Effect *ef, int16_t removing)
{
    int16_t saved_amount;
    uint16_t saved_type;

    if ((uint8_t)removing)
        return;
    if ((uint8_t)CombatantDistance(CurrentPlayer, pl) >= 2)
        return;
    saved_amount = DamageAmount;
    DamageAmount *= 2;
    if (DamageAmount > 0) {
        saved_type = DamageType;
        DamageType = DMG_MAGIC;
        PlayerMessage(CurrentPlayer, (uint8_t *)MsgGetsZapped, 10, 1);
        DamagePlayer(CurrentPlayer, DamageAmount, 0, 0);
        DamageAmount = saved_amount;
        DamageType = saved_type;
    }
}

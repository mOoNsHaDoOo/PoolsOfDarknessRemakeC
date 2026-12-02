/* poison_on_hit.c - module m25160 ($25160-$25344) of the original program.
 *
 * Creatures hit only by magic weapons, the ring of fire resistance,
 * regeneration, the minor globe of invulnerability (effect handlers, see
 * snakes_effect.c) and the poison of a monster's attack.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern uint8_t DamageDiceCount;   /* $77904 dice rolled for that damage */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern struct Player *ActionTarget;     /* $77918 target of the current action */

extern __far char FmtIsPoisoned[];      /* $25334 "is <effect name>" */
extern __far char MsgIsKilled5[];        /* $2533A */

#define DMG_FIRE            0x01
#define DMG_MAGIC           0x08

#define RACE_MONSTER        6
#define EF_REGENERATION_TICK 0x3e       /* regeneration comes back as this effect */
#define REGENERATION_PERIOD 60
#define SAVE_VS_POISON      0

/*
 * EmptyEffectHandler4   [$25160]
 */
void EmptyEffectHandler4(void)
{
}

/*
 * EffectNeedsMagicWeapon   [$25162]
 * The attack of CurrentPlayer does no damage unless its weapon has at
 * least the given bonus; a monster without weapon needs 2 * bonus + 3 hit
 * dice, anyone else without weapon does nothing.
 */
void EffectNeedsMagicWeapon(int16_t min_bonus)
{
    struct Item *weapon;
    uint8_t hit_dice;

    weapon = CurrentWeaponItem(CurrentPlayer);
    if (weapon != NULL) {
        if (weapon->bonus < (uint8_t)min_bonus)
            DamageAmount = 0;
    } else if (CurrentPlayer->race == RACE_MONSTER) {
        hit_dice = (uint8_t)min_bonus * 2 + 3;
        if (hit_dice > CurrentPlayer->highest_level)
            DamageAmount = 0;
    } else {
        DamageAmount = 0;
    }
}

/*
 * EffectNeedsPlus3Weapon   [$251be]
 */
void EffectNeedsPlus3Weapon(void)
{
    EffectNeedsMagicWeapon(3);
}

/*
 * EffectFireResistRing   [$251c8]
 * Fire does 2 less per die (at least 1 per die), +4 to the saving throw;
 * a fire that is not a spell has no further effect.
 */
void EffectFireResistRing(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t die;

    if ((uint8_t)removing)
        return;
    if ((DamageType & DMG_FIRE) && DamageAmount > 0) {
        for (die = 1; die <= DamageDiceCount; die++) {
            DamageAmount -= 2;
            if (DamageDiceCount > DamageAmount)
                DamageAmount = DamageDiceCount;
        }
        SaveRollValue += 4;
        if (!(DamageType & DMG_MAGIC))
            CancelIncomingEffect(0);
    }
}

/*
 * EffectRegeneration   [$25222]
 * Each period the creature regains a hit point.
 */
void EffectRegeneration(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (AddEffectUnlessSuppressed(pl, EF_REGENERATION_TICK, ef->param, REGENERATION_PERIOD) &&
        HealPlayer(pl, 1, 1))
        ReportHealing(pl);
}

/*
 * EffectMinorGlobe   [$2526e]
 * Spells of level 1 to 3 have no effect.
 */
void EffectMinorGlobe(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (CastingSpell != 0 && SpellTable[CastingSpell].spell_level <= 3)
        CancelIncomingEffect(0);
}

/*
 * PoisonOnHit   [$2529a]
 * The creature's target is poisoned unless it saves against poison (with
 * the given bonus); a poisoned target dies.
 */
void PoisonOnHit(struct Player *pl, int16_t save_bonus)
{
    int8_t saved;
    struct Effect *found;

    if (pl->turn == NULL)
        return;
    ActionTarget = pl->turn->target;
    saved = SavingThrow(ActionTarget, SAVE_VS_POISON, (int8_t)save_bonus);
    ApplySpellEffect(ActionTarget, EF_POISONED, 0, 0xff, 0, 1, saved,
                     (uint8_t *)FormatText((int32_t)FmtIsPoisoned, EffectNames[EF_POISONED]));
    WaitShort();
    if (FindEffect(ActionTarget, EF_POISONED, (uint8_t *)&found))
        KnockOut(ActionTarget, STATUS_DEAD, (int32_t)MsgIsKilled5);
}

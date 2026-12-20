/* effects_special.c - module m259d0 ($259D0-$25C98) of the original program.
 *
 * Effect handlers (see snakes_effect.c) of special monster abilities and
 * magic items: poison and paralysis attacks, displacement, immunities,
 * the constitution bonus to saving throws, a random second attack, an
 * aura of terror.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsTerrified[];     /* $25C8A */

/* displacement: bit 4 of the parameter, the first attack against the
 * creature in this combat has missed already */
#define DISPLACEMENT_USED   0x10

/* the bonus to the saving throws given by constitution 4..20: +1 for 4-6,
 * +2 for 7-10, +3 for 11-13, +4 for 14-17, +5 for 18-20.  For any other
 * value the original adds whatever its register D2 holds: the value the
 * caller left there (sic), read here with getreg. */
static uint8_t con_save_bonus(uint8_t con, uint8_t bonus)
{
    if (con >= 4 && con <= 6)
        bonus = 1;
    else if (con >= 7 && con <= 10)
        bonus = 2;
    else if (con >= 11 && con <= 13)
        bonus = 3;
    else if (con >= 14 && con <= 17)
        bonus = 4;
    else if (con >= 18 && con <= 20)
        bonus = 5;
#ifdef POD_FIX_BUGS
    /* fix: no bonus below 4, the highest above 20 (as in AD&D), instead
     * of the caller's register */
    else if (con > 20)
        bonus = 5;
    else
        bonus = 0;
#endif
    return bonus;
}

/*
 * EffectStrongPoisonAttack   [$259d0]
 * Handler of EF_STRONG_POISON_ATTACK: the target of the attack is poisoned (-2 to its saving
 * throw).
 */
void EffectStrongPoisonAttack(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        PoisonOnHit(pl, -2);
}

/*
 * EffectParalyzeAdjacentTarget   [$259e8]
 * An adjacent target is paralyzed by the poison (always).
 */
void EffectParalyzeAdjacentTarget(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if ((uint8_t)CombatantDistance(pl, pl->turn->target) < 2)
        ParalyzingPoison(pl, 100, 0);
}

/*
 * EffectDisplacement   [$25a22]
 * The first attack against the creature in a combat misses.  The flag
 * is cleared only when the combatants are placed (EVENT_PLACED: round 0,
 * HitRollValue 0), never at a new round.
 */
void EffectDisplacement(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (CombatRound == 0 && HitRollValue == 0) {
        ef->param &= 0x0f;
    } else if (!(ef->param & DISPLACEMENT_USED)) {
        HitRollValue = -1;
        ef->param |= DISPLACEMENT_USED;
    }
}

/*
 * EffectImmuneFear   [$25a6c]
 * The creature cannot be frightened: an incoming fear effect is
 * cancelled with its damage (not on removal).
 */
void EffectImmuneFear(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        CancelIncomingEffect(EF_FRIGHTENED);
}

/*
 * EffectImmuneFire   [$25a80]
 * (Without looking at the removing flag.)
 */
void EffectImmuneFire(void)
{
    CancelDamageOfType(DMG_FIRE);
}

/*
 * EffectConSaveBonus   [$25a8c]
 * The constitution bonus (dwarves, halflings) to the saving throws
 * against paralysis, rods and spells.
 */
void EffectConSaveBonus(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t caller_d2 = (uint8_t)__builtin_getreg(REG_D2);     /* see con_save_bonus */

    if ((uint8_t)removing)
        return;
    if (SavingThrowType == SAVE_VS_SPELL || SavingThrowType == SAVE_VS_ROD ||
        SavingThrowType == SAVE_VS_POISON)
        SaveRollValue += con_save_bonus(pl->ability[AB_CON].current, caller_d2);
}

/*
 * EffectElfTrait   [$25b0c]
 * Handler of EF_ELF_TRAIT (racial): 90% chance to resist charm and sleep.
 */
void EffectElfTrait(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && RollDice(1, 100) <= 90) {
        CancelIncomingEffect(EF_CHARMED);
        CancelIncomingEffect(EF_ASLEEP);
    }
}

/*
 * EffectConSaveBonusMagic   [$25b3c]
 * The same bonus against rods and spells only (gnomes).
 */
void EffectConSaveBonusMagic(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t caller_d2 = (uint8_t)__builtin_getreg(REG_D2);     /* see con_save_bonus */

    if ((uint8_t)removing)
        return;
    if (SavingThrowType == SAVE_VS_SPELL || SavingThrowType == SAVE_VS_ROD)
        SaveRollValue += con_save_bonus(pl->ability[AB_CON].current, caller_d2);
}

/*
 * EffectImmuneCold   [$25bb6]
 * The creature takes no damage and no effect from an attack with cold in
 * its DamageType (not on removal).
 */
void EffectImmuneCold(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (DamageType & DMG_COLD)
        CancelIncomingEffect(0);
}

/*
 * EffectRandomSecondAttacks   [$25bd2]
 * The second attack is made 8 times in 2 rounds one time in four, else 4.
 */
void EffectRandomSecondAttacks(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (RollDice(1, 4) == 1)
        pl->attacks[1] = 8;
    else
        pl->attacks[1] = 4;
}

/*
 * EffectTerrifyAura   [$25c02]
 * Every party member in good shape on the other side must save against
 * petrification (-4) or be terrified.
 */
void EffectTerrifyAura(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Player *member;
    struct Effect *found = NULL;

    AreaSpell = 1;
    for (member = PartyList; member != NULL; member = member->next) {
        if (member->combat_side == pl->combat_side || member->status != STATUS_OKAY)
            continue;
        if (!SavingThrow(member, SAVE_VS_PETRIFY, -4) &&
            !FindEffect(member, EF_TERRIFIED, &found))
            ApplySpellEffect(member, EF_TERRIFIED, 0, 0, 1, 1, 0, MsgIsTerrified);
    }
    AreaSpell = 0;
}

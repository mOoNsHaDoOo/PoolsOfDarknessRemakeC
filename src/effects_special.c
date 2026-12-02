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
#include "pod_vars.h"

extern uint16_t DamageType;        /* $76AD2 kind of the damage */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern uint8_t SavingThrowType;   /* $77903 kind of the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t CombatRound;       /* $75E21 round of the combat */
extern uint8_t AreaSpell;         /* $76C53 the spell being cast hits an area */

/* the builtin of SAS/C that reads a register (dos.h: getreg) */
extern long __builtin_getreg(int);
#define REG_D2  2

extern __far char MsgIsTerrified[];     /* $25C8A */

#define DMG_FIRE         0x01
#define DMG_COLD         0x02

/* displacement: bit 4 of the parameter, the first attack of the round
 * has missed already */
#define DISPLACEMENT_USED   0x10

/* saving throw kinds (SavingThrowType) */
#define SAVE_PARALYSIS      0
#define SAVE_PETRIFY        1
#define SAVE_ROD            2
#define SAVE_SPELL          4

#define EF_TERRIFIED        0x78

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
    return bonus;
}

/*
 * EffectPoisonAttackMinus2   [$259d0]
 * The target of the attack is poisoned (-2 to its saving throw).
 */
void EffectPoisonAttackMinus2(struct Player *pl, struct Effect *ef, int16_t removing)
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
 * The first attack of every round against the creature misses.  At the
 * start of the combat (round 0, no attack yet) the flag is cleared.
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
    uint8_t d2 = (uint8_t)__builtin_getreg(REG_D2);     /* see con_save_bonus */

    if ((uint8_t)removing)
        return;
    if (SavingThrowType == SAVE_SPELL || SavingThrowType == SAVE_ROD ||
        SavingThrowType == SAVE_PARALYSIS)
        SaveRollValue += con_save_bonus(pl->ability[AB_CON].current, d2);
}

/*
 * EffectResistCharmSleep90   [$25b0c]
 * 90% chance to resist charm and sleep.
 */
void EffectResistCharmSleep90(struct Player *pl, struct Effect *ef, int16_t removing)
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
    uint8_t d2 = (uint8_t)__builtin_getreg(REG_D2);     /* see con_save_bonus */

    if ((uint8_t)removing)
        return;
    if (SavingThrowType == SAVE_SPELL || SavingThrowType == SAVE_ROD)
        SaveRollValue += con_save_bonus(pl->ability[AB_CON].current, d2);
}

/*
 * EffectImmuneCold   [$25bb6]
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
        if (member->combat_side == pl->combat_side || member->status != 0)
            continue;
        if (!SavingThrow(member, SAVE_PETRIFY, -4) &&
            !FindEffect(member, EF_TERRIFIED, (uint8_t *)&found))
            ApplySpellEffect(member, EF_TERRIFIED, 0, 0, 1, 1, 0, (uint8_t *)MsgIsTerrified);
    }
    AreaSpell = 0;
}

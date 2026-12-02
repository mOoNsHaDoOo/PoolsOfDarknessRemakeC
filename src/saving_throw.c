/* saving_throw.c - module m22cee ($22CEE-$231C2) of the original program.
 *
 * Dice and the rules built on them: the to-hit rolls (of a script and of
 * a combatant), saving throws, dice and damage dice.  Also adding an
 * effect, a combatant leaving the fight, the end of invisibility when
 * attacking, the effects that end when a character goes down, curing an
 * effect.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t KnockOutEndsEffects[15];   /* $70E5C: effects that end when knocked out */
extern struct CombatantPosition CombatantPos[]; /* $7629C */
extern int8_t  HitRollValue;              /* $76952: the last d20 to hit */
extern uint8_t EffectPool[];              /* $775A2 */
extern uint8_t CriticalHit;                 /* $77900: the last hit was a critical one (roll above 16) */
extern uint8_t SaveSucceeded;             /* $77901 */
extern uint8_t SaveRollValue;             /* $77902 */
extern int8_t  SavingThrowType;           /* $77903 */
extern uint8_t DamageDiceCount;           /* $77904 */

extern __far char MsgIsCured[];         /* $231B8 */


#define ROLL_NATURAL_20     100         /* HitRollValue after a natural 20 */
#define CRITICAL_ABOVE      16

#define EF_DOOMED           0x76        /* every saving throw fails */

#define CONTROL_CHARMED     0xb3        /* Player.control of a charmed combatant */
#define STATUS_RUNNING      3           /* LeaveCombat: fled, keeps his hit points */

/* events (TriggerEvent) */
#define EV_TO_HIT           10
#define EV_SAVING_THROW     12
#define EV_ATTACKED         16

/*
 * EclAttackHits   [$22cee]
 * A to-hit roll of a script against target: d20 + bonus above his armour
 * class (encoded) hits; 1 always misses, 20 counts as 100.  Effects of the
 * target can change the roll (a negative roll misses).
 */
int8_t EclAttackHits(Player *target, int16_t bonus)
{
    int8_t hit = 0;

    HitRollValue = (int8_t)RollDice(1, 20);
    if (HitRollValue <= 1)
        return hit;
    CriticalHit = HitRollValue > CRITICAL_ABOVE;
    if (HitRollValue == 20)
        HitRollValue = ROLL_NATURAL_20;
    TriggerEvent(EV_ATTACKED, (uint8_t *)&target);
    if (HitRollValue < 0)
        return hit;
    if (HitRollValue + (uint8_t)bonus > target->armor_class)
        hit = 1;
    CriticalHit = CriticalHit && hit;
    return hit;
}

/*
 * AttackRoll   [$22d80]
 * A combatant attacks: he stops being invisible, then hits when d20 +
 * his THAC0 (encoded) + bonus reaches needed.  The bonus of the party
 * depends on the difficulty level, the monsters' is set by the scripts.
 * The target pointer is passed as two words (target_hi, target_lo), as
 * the generated callers do; the effects see it through its address.
 */
int8_t AttackRoll(Player *attacker, int16_t target_hi, int16_t target_lo, int16_t needed)
{
    int8_t hit = 0;
    int8_t result = 0;
    int8_t bonus;

    RemoveInvisibility(attacker);
    HitRollValue = (int8_t)RollDice(1, 20);
    if (HitRollValue <= 1)
        return result;
    CriticalHit = HitRollValue > CRITICAL_ABOVE;
    if (HitRollValue == 20)
        HitRollValue = ROLL_NATURAL_20;
    TriggerEvent(EV_TO_HIT, (uint8_t *)&attacker);
    TriggerEvent(EV_ATTACKED, (uint8_t *)&target_hi);   /* the Player* of the target */

    if (attacker->combat_side == 0) {
        bonus = GameVars->party_hit_bonus;
        switch (GameVars->difficulty) {
        case 1: bonus += 2; break;
        case 2: bonus += 1; break;
        case 4: bonus -= 1; break;
        case 5: bonus -= 2; break;
        }
    } else {
        bonus = GameVars->monster_hit_bonus;
    }
    if (HitRollValue >= 0 && HitRollValue + attacker->thac0 + bonus >= (uint8_t)needed) {
        hit = 1;
        result = 1;
    }
    CriticalHit = CriticalHit && hit;
    return result;
}

/*
 * SavingThrow   [$22e88]
 * d20 + the character's bonus + bonus against his saving throw of the
 * given type; 1 always fails (also when doomed), 20 always succeeds.
 * Effects can change SaveRollValue.
 */
int8_t SavingThrow(Player *pl, int16_t type, int16_t bonus)
{
    int8_t kind = (int8_t)type;
    uint8_t found[4];

    SaveSucceeded = 1;
    SaveRollValue = (uint8_t)RollDice(1, 20);
    if (FindEffect(pl, EF_DOOMED, found))
        SaveRollValue = 1;
    switch (SaveRollValue) {
    case 1:
        SaveSucceeded = 0;
        break;
    case 20:
        SaveSucceeded = 1;
        break;
    default:
        SaveRollValue = SaveRollValue + pl->save_bonus + (int8_t)bonus;
        SavingThrowType = kind;
        TriggerEvent(EV_SAVING_THROW, (uint8_t *)&pl);
        SaveSucceeded = SaveRollValue >= pl->saving_throw[kind];
        break;
    }
    return (int8_t)SaveSucceeded;
}

/*
 * RollDice   [$22f4e]
 * count dice of sides faces.
 */
int16_t RollDice(int16_t count, int16_t sides)
{
    int16_t total = 0;
    uint8_t n;

    if ((uint8_t)count != 0) {
        for (n = 1; n <= (uint8_t)count; n++)
            total = Random((uint8_t)sides) + total + 1;
    }
    return total;
}

/*
 * RollDamageDice   [$22f82]
 * Damage dice: remembers the number of dice; the total is cut to a byte.
 */
int16_t RollDamageDice(int16_t count, int16_t sides)
{
    DamageDiceCount = (uint8_t)count;
    return (uint8_t)RollDice((uint8_t)count, (uint8_t)sides);
}

/*
 * AddEffect   [$22fac]
 * Appends a new effect at the end of the character's list.
 */
void AddEffect(Player *pl, int16_t type, int16_t duration, int16_t param, int16_t call_on_remove)
{
    struct Effect *eff;
    struct Effect *last;

    PoolAlloc((uint8_t *)&eff, sizeof(struct Effect), EffectPool);
    if (pl->effects == NULL) {
        pl->effects = eff;
    } else {
        for (last = pl->effects; last->next != NULL; last = last->next)
            ;
        last->next = eff;
    }
    eff->next = NULL;
    eff->type = (uint8_t)type;
    eff->duration = duration;
    eff->call_on_remove = (uint8_t)call_on_remove;
    eff->param = (uint8_t)param;
}

/*
 * LeaveCombat   [$23026]
 * An active combatant leaves the combat map (flees, turned, ...): his
 * figure goes, he gets the new status (and 0 hit points unless running);
 * if his turn was under way, his effects of the moment end.
 */
void LeaveCombat(Player *pl, int16_t status, int32_t message)
{
    uint8_t index;

    if (!pl->active)
        return;
    index = (uint8_t)CombatantIndex(pl);
    SetCombatantFrame(pl, 3, 0);
    PlayerMessage(pl, (uint8_t *)message, 10, 1);
    pl->active = 0;
    pl->status = (uint8_t)status;
    if (pl->status != STATUS_RUNNING)
        pl->hp = 0;
    DrawCombatCellAt(0, 0, index);
    UpdateScreen();
    CombatantPos[index].on_map = 0;
    RebuildOccupancy();
    if (ResetCombatTurn(pl))
        DropEffects(pl);
}

/*
 * RemoveInvisibility   [$230be]
 * Attacking ends the Invisibility spells on the attacker.
 */
void RemoveInvisibility(Player *pl)
{
    Player *eff;

    while (FindEffect(pl, EF_INVISIBLE_SPELL, (uint8_t *)&eff))
        RemoveEffect(pl, EF_INVISIBLE_SPELL, eff);
}

/*
 * DropEffects   [$230fc]
 * The effects that need a conscious character end (sleep, hold, charm,
 * ...); a charmed combatant (confused $4D) goes back to the party side.
 */
void DropEffects(Player *pl)
{
    uint8_t i;
    uint8_t found[4];

    for (i = 1; i <= 15; i++)
        RemoveEffect(pl, KnockOutEndsEffects[i - 1], NULL);
    if (FindEffect(pl, EF_CONFUSED_4D, found) && pl->control == CONTROL_CHARMED)
        pl->combat_side = 0;
}

/*
 * CureEffect   [$2315a]
 * Removes the effect type, if the character has it, saying he is cured.
 */
int8_t CureEffect(Player *pl, int16_t type)
{
    int8_t cured = 0;
    Player *eff;

    if (FindEffect(pl, (uint8_t)type, (uint8_t *)&eff)) {
        PlayerMessage(pl, (uint8_t *)MsgIsCured, 10, 1);
        RemoveEffect(pl, (uint8_t)type, eff);
        cured = 1;
    }
    return cured;
}

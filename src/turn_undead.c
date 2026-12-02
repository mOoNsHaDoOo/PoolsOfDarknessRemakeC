/* turn_undead.c - module m18a0c ($18A0C-$18E30) of the original program.
 *
 * Attacks per round (given per two rounds: odd rounds round up), whether
 * a combatant may attack another (the scripts can forbid it), and the
 * cleric's (or paladin's) Turn Undead.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern struct ItemType *ItemTypes;      /* $76968 */
extern uint8_t CombatRound;               /* $75E21 */
extern uint8_t RedrawCombatPanel;         /* $75E26 */
extern int8_t TurnUndeadTable[];                /* $70D96 turn undead table: 11 cleric levels per undead type */
extern uint8_t RoundAttacks;                 /* $76ACD attacks of the round (the effects may change it) */
extern uint8_t RoundAttacksExtra;                 /* $76ACE cleared with it */
extern int8_t IgnoredTurnEnd;                  /* $76AD5 result of ResetCombatTurn, not used */
extern int8_t AttackForbidden;                  /* $76AD6 the scripts forbid the attack */
extern struct Player *SavedAttackTarget;        /* $76AD8 target saved during the attack event */

extern __far char MsgTurnsUndead[];     /* $18DF6 */
extern __far char MsgIsTurned[];        /* $18E06 */
extern __far char MsgIsDestroyed[];     /* $18E10 */
extern __far char MsgNothingHappens[];  /* $18E1D */

/* turn undead table: >0 roll on d20 needed to turn, <=0 destroyed
 * (-roll needed); row undead_type - 1, column cleric level 0..10 */
#define TURN_CHANCE(type, lvl)  TurnUndeadTable[((int8_t)(type) - 1) * 11 + (lvl)]

#define EVENT_MAY_ATTACK     0          /* TriggerEvent: an attack is declared */
#define EVENT_IS_TARGET      1          /* ... the target is chosen */
#define EVENT_ROUND_ATTACKS  0x12       /* attacks of the round computed */

#define STATUS_GONE          8
#define LEAVE_TURNED         3          /* LeaveCombat: runs away */
#define FRAME_HIT            3          /* SetCombatantFrame */
#define SEARCH_RANGE         13         /* FindUndead: squares searched */
#define MAX_DESTROYED        6          /* the destroyed ones add to the count up to this */

/*
 * ComputeAttacksThisRound   [$18a0c]
 * Attacks of the combatant's first attack this round: the base attacks,
 * or the rate of fire of its missile weapon (at least 2 per 2 rounds, no
 * more than the ammunition left).  Once it has attacked the number can
 * only go down.
 */
void ComputeAttacksThisRound(struct Player *pl)
{
    uint8_t missile = 0;
    uint8_t before, attacks, ammo_left;
    struct Item *ammo;

    before = pl->attacks[0];
    pl->attacks[0] = pl->attacks_base[0];
    if (HasRangedWeapon(pl) && GetAmmunition(pl, (uint8_t *)&ammo)) {
        missile = 1;
        attacks = ItemTypes[pl->readied[0]->type].rate;
        if (attacks < 2)
            attacks = 2;
        RoundAttacks = attacks;
    } else {
        RoundAttacks = pl->attacks[0];
    }
    RoundAttacksExtra = 0;
    TriggerEvent(EVENT_ROUND_ATTACKS, (uint8_t *)&pl);
    attacks = HalfRound(RoundAttacks);
    if (missile && ammo != NULL) {
        ammo_left = 1;
        if (ammo != NULL && ammo->quantity > ammo_left)
            ammo_left = ammo->quantity;
        if (ammo_left < attacks && ammo->quantity != 0)
            attacks = ammo_left;
    }
    if (!pl->turn->has_attacked || attacks < before)
        pl->attacks[0] = attacks;
    else
        pl->attacks[0] = before;
}

/*
 * HalfRound   [$18afe]
 * Attacks in this round out of `attacks' per two rounds: rounded up in
 * odd rounds, down in even ones.
 */
int8_t HalfRound(int16_t attacks)
{
    uint8_t n = (uint8_t)attacks;

    if (IsOdd(CombatRound))
        n++;
    return (int8_t)(n / 2);
}

/*
 * CanAttack   [$18b30]
 * True when the attacker may attack the target: always itself, never
 * nobody; an ally only with same_side_ok; the scripts can forbid it
 * (AttackForbidden) when the target is chosen and when the attack is declared.
 */
int8_t CanAttack(struct Player *attacker, struct Player *target, int16_t same_side_ok)
{
    struct Player *saved;

    if (target == NULL)
        return 0;
    if (attacker == target)
        return 1;

    AttackForbidden = 0;
    saved = CurrentPlayer;
    CurrentPlayer = attacker;
    TriggerEvent(EVENT_IS_TARGET, (uint8_t *)&target);
    CurrentPlayer = saved;
    if (!AttackForbidden && (target->combat_side != attacker->combat_side || (int8_t)same_side_ok)) {
        SavedAttackTarget = attacker->turn->target;
        attacker->turn->target = target;
        TriggerEvent(EVENT_MAY_ATTACK, (uint8_t *)&attacker);
        attacker->turn->target = SavedAttackTarget;
    } else {
        AttackForbidden = 1;
    }
    return (int8_t)!AttackForbidden;
}

/*
 * TurnUndead   [$18be8]
 * One d20 roll against every undead found around (FindUndead): the table
 * gives, by undead type and cleric level (paladins count two levels
 * less), the roll that turns it (it flees) or destroys it.  The number of
 * undead affected is rolled at the first success: d12, or d6+6 when they
 * are destroyed; destroyed ones up to six do not count.
 */
void TurnUndead(struct Player *cleric)
{
    uint8_t any = 0;
    uint8_t max_destroyed, roll, count;
    int8_t level, chance;
    struct Player *undead;
    int8_t search;

    PlayerMessage(cleric, (uint8_t *)MsgTurnsUndead, 10, 0);
    ClearStatusLine();
    WaitShort();
    cleric->turn->turned_undead++;
    search = SEARCH_RANGE;
    max_destroyed = MAX_DESTROYED;
    roll = (uint8_t)RollDice(1, 20);

    level = (uint8_t)ClassLevel(cleric, CL_CLERIC);
    if ((int16_t)(uint8_t)ClassLevel(cleric, CL_PALADIN) - 2 > level)
        level = (uint8_t)ClassLevel(cleric, CL_PALADIN) - 2;
    if (level > 8)
        level = (level < 14) ? 9 : 10;
    if ((int16_t)GameVars->turn_undead_penalty > level)
        level = 0;
    else
        level -= GameVars->turn_undead_penalty;

    count = 0xff;               /* not rolled yet */
    while (FindUndead(cleric, &undead, &search) && count != 0) {
        chance = TURN_CHANCE(undead->undead_type, level);
        if (count == 0xff) {
            if (chance < 0)
                count = (uint8_t)RollDice(1, 6) + 6;
            else
                count = (uint8_t)RollDice(1, 12);
        }
        if (AbsByte(chance) > roll) {
            search--;
            continue;
        }
        any = 1;
        SetCombatantFrame(undead, FRAME_HIT, 0);
        RedrawCombatPanel = 1;
        ShowCombatantPanel(undead);
        if (chance > 0) {
            LeaveCombat(undead, LEAVE_TURNED, (int32_t)MsgIsTurned);
        } else {
            PlayerMessage(undead, (uint8_t *)MsgIsDestroyed, 10, 0);
            CombatantFalls(undead);
            undead->status = STATUS_GONE;
            undead->active = 0;
        }
        if (max_destroyed != 0)
            max_destroyed--;
        count--;
        if (count == 0 && max_destroyed != 0 && chance < 0)
            count++;
        ClearMessageArea();
    }
    if (!any)
        ShowStatus((int32_t)MsgNothingHappens);
    CountCombatSides();
    IgnoredTurnEnd = ResetCombatTurn(cleric);
    ClearMessageArea();
}

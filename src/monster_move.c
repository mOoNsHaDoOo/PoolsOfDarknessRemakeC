/* monster_move.c - module m16828 ($16828-$16F84) of the original program.
 *
 * Decisions of a combatant under the computer's control: turning undead,
 * casting a spell, and walking towards its target (or away from the
 * party when fleeing).  A step that is blocked is retried in other
 * directions, by a deviation pattern of the combatant.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtMoveLeftPadded[];  /* $16F4A */
extern __far char FmtMoveLeft2[];       /* $16F67 */

extern uint8_t StepTurns[][6];           /* $70D42 [deviation][try] turn of the try-th step */
extern struct CombatTile CombatTileInfo[]; /* $71C3A */
extern uint8_t TurnIsVisible;             /* $75E25 the combatant taking his turn is seen by the party */
extern uint8_t MoraleValue;                 /* bonus of the party's allies to dare an attack */
extern uint8_t MonsterMoveCount;                 /* steps blocked in this turn */
extern uint8_t EnemyStrength;
extern uint8_t LastMoveDirection;
extern uint8_t HasAmmunition;
extern uint8_t PartyFacing;
extern uint8_t MagicOn;
extern uint8_t UndeadMonsterCount;
/* SAS/C built-in: the value of a register (see MonsterMove) */
extern long __builtin_getreg(int);
#define REG_D5  5

extern void CheckCombatantInCloud(struct Player *pl, int16_t p2, int16_t p3);  /* assembler */

#define AllyBoldness     MoraleValue
#define BlockedSteps     MonsterMoveCount
#define IMPASSABLE       0xff

#define CLASS_CLERIC     0
#define CLASS_DRUID      1
#define CLASS_MAGIC_USER 2
#define CLASS_PALADIN    3
#define CLASS_RANGER     4
#define CLASS_IS_THIEF   5      /* Player.char_class: thieves do not walk up to the enemy */

/* clouds the step leads into (third output of ProbeCombatStep) */
#define CLOUD_STINKING   0x1b
#define CLOUD_FIRE       0x1c
#define CLOUD_POISON     0x1d

#define STEP_TRIES       6      /* tries 1..5 */

/*
 * AiTryTurnUndead   [$16828]
 * A cleric (or paladin above level 2) that has not used his turning on
 * all the undead and sees some turns them.
 */
int8_t AiTryTurnUndead(struct Player *pl)
{
    int8_t turned = 0;
    uint8_t found[4];             /* outputs of FindUndead */
    uint8_t range;

    if (pl->turn->fleeing)
        return 0;
    range = 0xd;
    if (pl->turn->turned_undead < UndeadMonsterCount &&
        ((uint8_t)ClassLevel(pl, CLASS_CLERIC) > 0 || (uint8_t)ClassLevel(pl, CLASS_PALADIN) > 2) &&
        FindUndead(pl, found, (int32_t)&range)) {
        turned = 1;
        TurnUndead(pl);
    }
    return turned;
}

/*
 * AiTryUseItem   [$168a6]
 * The computer never uses items: always 0.
 */
int8_t AiTryUseItem(struct Player *pl)
{
    int8_t used = 0;

    return used;
}

/*
 * AiTryCast   [$168b6]
 * Where magic works, a monster (or a party member with the MagicOn cheat)
 * that can cast picks a spell; the more levels of spell casting classes,
 * the less often it casts (roll 1d100 above 4 x levels), and only spells
 * whose AI level passes 1d5.  Returns what BeginCasting reports (the turn
 * is over).
 */
int8_t AiTryCast(struct Player *pl)
{
    int8_t cast = 0;
    uint8_t result;               /* address passed to BeginCasting */
    uint8_t spell;
    uint8_t levels;
    int16_t sum;

    if (pl->turn->fleeing)
        return cast;
    if (GameVars->no_magic || !pl->turn->can_cast || (pl->control < 0x7f && !MagicOn))
        return cast;
    result = 0;
    spell = AiChooseSpell(pl);      /* the original also passes a pointer it ignores */
    sum = (uint8_t)ClassLevel(pl, CLASS_MAGIC_USER);
    sum += (uint8_t)ClassLevel(pl, CLASS_PALADIN);
    sum += (uint8_t)ClassLevel(pl, CLASS_RANGER);
    sum += (uint8_t)ClassLevel(pl, CLASS_DRUID);
    levels = (uint8_t)sum << 2;
    if (spell && RollDice(1, 100) > levels && RollDice(1, 5) <= SpellTable[spell].ai_level)
        BeginCasting(spell, 1, (int32_t)&result);
    cast = result;
    return cast;
}

/*
 * AiStepDirection   [$169ca]
 * Whether the try-th step (1..5) from direction base can be taken: the
 * direction turns by the combatant's deviation pattern.  *off_map is set
 * when the step leaves the map.  The step must be free and cost less than
 * the movement left; a combatant not forced to flee avoids stinking and
 * fire clouds (unless protected).  The test of the poison cloud is broken
 * in the original (it never avoids it).
 */
int8_t AiStepDirection(struct Player *pl, int16_t try_word, int16_t base_word, uint8_t *off_map)
{
    uint8_t occupant, tile, cloud;    /* outputs of ProbeCombatStep */
    uint8_t found[4];
    int8_t ok = 0;
    uint8_t dir, cost, turn;

    *off_map = 0;
    turn = StepTurns[pl->turn->step_deviation][(uint8_t)try_word];
    dir = ((uint8_t)base_word + turn) % 8;
    ProbeCombatStep(pl, dir, &occupant, &tile, &cloud);
    if (tile == 0) {
        *off_map = 1;
        return ok;
    }
    if (CombatTileInfo[tile].move_cost == IMPASSABLE)
        return 0;
    if (IsOdd(dir))
        cost = CombatTileInfo[tile].move_cost * 3;
    else
        cost = CombatTileInfo[tile].move_cost * 2;
    if (occupant || cost >= pl->turn->movement_left)
        return ok;
    switch (cloud) {
    case CLOUD_STINKING:
        if (!pl->turn->forced_flee)
            cost = pl->turn->movement_left + 1;
        break;
    case CLOUD_FIRE:
        if (!FindEffect(pl, EF_WITHIN_GLOBE_OF_INVULNERABILITY, found) &&
            !(pl->creature_flags2 & 0x10) && !pl->turn->forced_flee)
            cost = pl->turn->movement_left + 1;
        break;
    case CLOUD_POISON:
        if (!FindEffect(pl, EF_NAUSEATED, found) &&
            !FindEffect(pl, EF_IN_MINOR_GLOBE_OF_INVULNERABILITY, found) &&
            !pl->turn->forced_flee &&
            ((pl->creature_flags2 == 0) & 0x18))           /* sic: always 0 */
            cost = pl->turn->movement_left + 1;
        break;
    }
    if (pl->turn->movement_left >= cost)
        ok = 1;
    return ok;
}

/*
 * MonsterMove   [$16b92]
 * Walks the combatant one step: towards his target, or (fleeing) away
 * from the party's side.  It ends the turn instead without movement or
 * initiative, for thieves that are not fleeing, and for the party's
 * allies afraid of a strong enemy.  A combatant blocked twice in a turn
 * forgets his target, three times stops.  Without movement left it may
 * still cast a spell.  When the deviation pattern is out of range the
 * original uses as step direction what its caller left in register D5:
 * the same value is read here.
 */
void MonsterMove(struct Player *pl)
{
    uint8_t dir = (uint8_t)__builtin_getreg(REG_D5);    /* see above */
    int8_t done;
    uint8_t try;
    uint8_t base;
    uint8_t off_map;              /* address passed to AiStepDirection */

    done = 0;
    if (pl->turn->movement_left / 2 < 10)
        PrintAt(0, 0x18, 10, 0,
                FormatText((int32_t)FmtMoveLeftPadded, ByteToText(pl->turn->movement_left / 2)));
    else
        PrintAt(0, 0x18, 10, 0,
                FormatText((int32_t)FmtMoveLeft2, ByteToText(pl->turn->movement_left / 2)));
    if (CheckCombatHotkeys(pl))
        return;

    if (pl->turn->movement_left / 2 <= 0 || pl->turn->initiative <= 0 ||
        ((pl->control & 0x80) &&
         RollDice(1, 100) + AllyBoldness < EnemyStrength && pl->combat_side != 1) ||
        (!pl->turn->fleeing && pl->char_class == CLASS_IS_THIEF)) {
        if (pl->turn->movement_left / 2 == 0 && !pl->turn->fleeing)
            done = AiTryCast(pl);
        if (!done)
            done = MonsterEndTurn(pl);
        return;
    }

    if (!pl->turn->fleeing) {
        base = DirectionToward(pl, pl->turn->target);
    } else {
        pl->turn->step_deviation = (uint8_t)RollDice(1, 2);
        base = PartyFacing - ((PartyFacing + 2) % 4) / 2 + 1;
        if (pl->combat_side == 0)
            base += 4;
        base %= 8;
    }
    off_map = 0;
    done = 0;
    for (try = 1; try < STEP_TRIES && !done; ) {
        if (AiStepDirection(pl, try, base, &off_map))
            break;
        if (pl->turn->fleeing && off_map)
            done = CombatFlee(pl);
        else
            try++;
    }
    if (done) {
        /* fled off the map */
        pl->turn->movement_left = 0;
        pl->turn->fleeing = 0;
        done = ResetCombatTurn(pl);
    } else {
        if (try < STEP_TRIES && pl->turn->step_deviation < 7)
            dir = (StepTurns[pl->turn->step_deviation][try] + base) % 8;
        if (try == STEP_TRIES || (dir + 4) % 8 == LastMoveDirection) {
            /* blocked, or going back: another pattern */
            BlockedSteps++;
            pl->turn->step_deviation = pl->turn->step_deviation % 6 + 1;
            if (BlockedSteps > 1) {
                pl->turn->target = NULL;
                if (BlockedSteps > 2) {
                    pl->turn->movement_left = 0;
                    done = 1;
                } else if (!AiPickTarget(pl, 0xff, 1, 0, 0)) {
                    done = MonsterEndTurn(pl);
                }
            }
        }
        if (try < STEP_TRIES)
            LastMoveDirection = dir;
        else
            done = 1;
    }
    if (done)
        return;

    TurnIsVisible = (HasAmmunition || CombatantVisible(pl, 0) || pl->combat_side == 0);
    CenterOnCombatant(pl, dir, 0, 0);
    CombatAttacks(pl, pl->turn->facing);
    if (!pl->active) {
        done = ResetCombatTurn(pl);
        return;
    }
    if (pl->turn->movement_left > 0)
        CombatStep(pl, pl->turn->facing);
    if (!pl->active || IsHelpless(pl))
        done = ResetCombatTurn(pl);
    CheckCombatantInCloud(pl, 0, 0);
}

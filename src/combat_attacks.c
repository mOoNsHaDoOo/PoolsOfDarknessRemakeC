/* combat_attacks.c - module m18334 ($18334-$18A0C) of the original program.
 *
 * Moving on the combat map: a step costs movement points by terrain
 * (diagonal steps half as much again), combatants on guard next to the new
 * square strike, and enemies that are left behind get a free attack
 * before the step.  Also the attempt to flee the combat.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern union CombatantIndex Combatants; /* $75E2A */
extern struct CombatPos CombatantPos[]; /* $7629C */
extern uint8_t NearCombatants[];               /* $7696C combatants found by CombatantsNear */
extern int8_t DirDX[];                    /* $71C2C step of a direction (0..7, 8 none) */
extern int8_t DirDY[];                    /* $71C35 */
extern struct TerrainInfo CombatTileInfo[]; /* $71C3A */
extern uint8_t RedrawCombatPanel;         /* $75E26 */
extern uint8_t TurnIsVisible;                 /* $75E25 the moves are shown on the map */
extern int8_t IgnoredTurnEnd;                  /* $76AD5 AttackTarget output, not used */

extern __far char MsgGotAway[];         /* $189F0 */
extern __far char MsgEscapeBlocked[];   /* $189F9 */

#define NEAR_INDEX(n)     NearCombatants[(n) - 1]
#define NEAR_COMBATANT(n) Combatants.by_index[NEAR_INDEX(n)]

#define DIR_NONE          8
#define SOUND_STEP        0x0b
#define LEAVE_ESCAPED     3     /* LeaveCombat: got away */
#define MAX_NEAR          12    /* combatants that can stand around one */

/*
 * GuardAttacks   [$18334]
 * Every combatant on guard next to the mover (and not helpless) attacks
 * it once and stops guarding.
 */
void GuardAttacks(struct Player *mover)
{
    uint8_t count, i;
    struct Player *guard;
    int8_t ended;               /* AttackTarget output, not used */
    int8_t x, y;

    count = CombatantsNear(mover, 1, 0);
    for (i = 1; i <= count; i++) {
        if (!mover->active)
            continue;
        guard = NEAR_COMBATANT(i);
        if (!guard->turn->guarding || IsHelpless(guard))
            continue;
        y = CombatantY(mover);
        x = CombatantX(mover);
        CenterView(x, y, 2, DIR_NONE);
        guard->turn->guarding = 0;
        RecordAttack(guard, mover);
        AttackTarget(guard, mover, 0, NULL, &ended);
    }
}

/*
 * CombatStep   [$183e0]
 * Moves the combatant one square in direction dir: pays the movement
 * points, follows it with the view, plays the step sound, then the guards
 * around strike.  A combatant that falls or becomes helpless stops.
 */
void CombatStep(struct Player *mover, int16_t dir)
{
    uint8_t idx, cost, zoom;
    int8_t x0, y0, x, y;

    idx = (uint8_t)CombatantIndex(mover);
    x0 = (int8_t)CombatantPos[idx].x;
    y0 = (int8_t)CombatantPos[idx].y;
    x = x0 + DirDX[(uint8_t)dir];
    y = y0 + DirDY[(uint8_t)dir];
    if (IsOdd((uint8_t)dir))
        cost = CombatTileInfo[Combatants.map->cell[y][x]].move_cost * 3;        /* diagonal */
    else
        cost = CombatTileInfo[Combatants.map->cell[y][x]].move_cost * 2;
    if (cost > mover->turn->movement_left)
        mover->turn->movement_left = 0;
    else
        mover->turn->movement_left -= cost;

    zoom = 1;
    if (mover->auto_control) {
        zoom = 3;
        if (!InView(x - Combatants.map->view_x, y - Combatants.map->view_y) && TurnIsVisible)
            CenterView(x0, y0, 2, DIR_NONE);
    }
    if (TurnIsVisible)
        DrawCombatCellAt(0, 0, idx);
    CombatantPos[idx].x = x;
    CombatantPos[idx].y = y;
    RebuildOccupancy();
    if (TurnIsVisible)
        CenterView(x, y, zoom, DIR_NONE);
    mover->turn->attacks_received = 0;
    mover->turn->off_facing_sum = 0;
    PlaySound(SOUND_STEP);
    GuardAttacks(mover);
    if (!mover->active || IsHelpless(mover))
        mover->turn->movement_left = 0;
}

/*
 * CombatAttacks   [$185cc]
 * Before a step in direction dir: every enemy next to the mover that will
 * not be next to it after the step (and is not helpless, fleeing or
 * befuddled) gets a free attack with its best attack, if it can strike in
 * melee.  One that has already acted this round and was attacked must
 * also face the mover.
 */
void CombatAttacks(struct Player *mover, int16_t dir)
{
    uint8_t idx, count, count_after, i, j, k, attack;
    uint8_t facing;
    uint8_t left_behind[MAX_NEAR];   /* indexes into Combatants, 0 = none */
    uint8_t found[4];
    uint8_t still_near, attacked;
    struct Player *enemy, *old_target;
    int8_t ex, ey, mx, my;

    idx = (uint8_t)CombatantIndex(mover);
    count = CombatantsNear(mover, 1, 0);
    if (count == 0)
        return;

    ClearMem((int32_t)left_behind, MAX_NEAR);
    k = 1;
    for (i = 1; i <= count; i++) {
        if (!IsHelpless(NEAR_COMBATANT(i)) && !NEAR_COMBATANT(i)->turn->forced_flee &&
            !FindEffect(NEAR_COMBATANT(i), EF_BEFUDDLED, found)) {
            left_behind[k - 1] = NEAR_INDEX(i);
            k++;
        }
    }
    count = k - 1;

    /* who is still next to it after the step */
    CombatantPos[idx].x += DirDX[(uint8_t)dir];
    CombatantPos[idx].y += DirDY[(uint8_t)dir];
    count_after = CombatantsNear(mover, 1, 0);
    CombatantPos[idx].x -= DirDX[(uint8_t)dir];
    CombatantPos[idx].y -= DirDY[(uint8_t)dir];
    for (i = 1; i <= count; i++) {
        still_near = 0;
        for (j = 1; j <= count_after; j++) {
            if (left_behind[i - 1] == NEAR_INDEX(j))
                still_near = 1;
        }
        if (still_near)
            left_behind[i - 1] = 0;
    }

    for (i = 1; i <= count; i++) {
        if (left_behind[i - 1] == 0 || !mover->active)
            continue;
        RedrawCombatPanel = 1;
        TurnIsVisible = 1;
        attacked = 0;
        enemy = Combatants.by_index[left_behind[i - 1]];
        if (!CanAttack(enemy, mover, 0))
            continue;
        if (HasRangedWeapon(enemy) && !IsThrowingWeaponReadied(enemy))
            continue;
        for (facing = enemy->turn->facing + 6; facing <= enemy->turn->facing + 10; facing++) {
            if (attacked)
                continue;
            if (enemy->turn->initiative <= 0 && enemy->turn->attacks_received) {
                my = CombatantY(mover);
                mx = CombatantX(mover);
                ey = CombatantY(enemy);
                ex = CombatantX(enemy);
                if (!InFrontArc(ex, ey, mx, my, facing % 8))
                    continue;
            }
            /* its last attack that has blows left (at least one blow) */
            attack = enemy->attacks_base[0] ? 1 : 2;
            for (j = 1; j <= 2; j++) {
                if (enemy->attacks[j - 1] != 0)
                    attack = j;
            }
            if (enemy->attacks[attack - 1] == 0)
                enemy->attacks[attack - 1] = 1;
            enemy->turn->attack_index = attack;
            old_target = enemy->turn->target;
            AttackTarget(enemy, mover, 1, NULL, &IgnoredTurnEnd);
            attacked = 1;
            enemy->turn->target = old_target;
            if (mover->active) {
                RedrawCombatPanel = 1;
                ShowCombatantPanel(mover);
            }
        }
    }
}

/*
 * CombatFlee   [$1895c]
 * The combatant tries to leave the combat: it gets away when no enemy is
 * left, or when it is faster than the fastest of the other side (same
 * speed: one chance in two).  Ends its turn.
 */
int8_t CombatFlee(struct Player *pl)
{
    uint8_t escaped = 0;
    uint8_t speed, their_speed;

    if (!CombatantsNear(pl, 0xff, 0)) {
        escaped = 1;
    } else {
        speed = (uint8_t)ComputeMovement(pl) / 2;
        their_speed = SideMaxMovement(pl);
        if (their_speed < speed)
            escaped = 1;
        else if (their_speed == speed && RollDice(1, 2) == 1)
            escaped = 1;
    }
    if (escaped)
        LeaveCombat(pl, LEAVE_ESCAPED, (int32_t)MsgGotAway);
    else
        ShowStatus((int32_t)MsgEscapeBlocked);
    return ResetCombatTurn(pl);
}

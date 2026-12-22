/* aim_cursor.c - module m1aa22 ($1AA22-$1B466) of the original program.
 *
 * Aiming in combat.  The player cycles through the combatants in sight
 * that may be attacked (Next, Prev), aims manually (TargetMenu, also with
 * the keypad), centres the view, and takes the target; the computer picks
 * a random enemy in range.  Also the Ctrl-X cheat: with the right word on
 * the command line, the gods kill all the opponents.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"
#include "pod_keys.h"

extern struct AreaHit AimTargets[];   /* $76D50 [1..AimTargetCount] */
extern uint8_t AimTargetIndex;            /* $76D4E */
extern uint8_t AimTargetCount;            /* $76E44 */
extern int8_t AimPrevX, AimPrevY;         /* $76E45 square of the previous target */
extern int8_t AimTargetX, AimTargetY;     /* $76E47 square of the target */
extern struct Player *AimTarget;        /* $76E4A */
extern uint8_t AimRange;                  /* $76E4E */
extern int8_t AimCycleStep;               /* $76E4F step of the cycling after each menu answer */
extern uint16_t AimKey;                    /* $76E50 answer of the aiming menu */

extern __far char MsgGodsIntervene[];   /* $1B452 */


#define AIM_ENTRY_COMBATANT()  COMBATANT(AimTargets[AimTargetIndex].combatant)
#define AIM_ENTRY_POS()        CombatantPos[AimTargets[AimTargetIndex].combatant]

#define CHEAT_ARG         3             /* GetProgramArg: the cheat word */

/* AimCycleTarget: move AimTargetIndex by step, wrapping around */
static void step_index(int8_t step)
{
    AimTargetIndex += step;
    if (AimTargetIndex == 0)
        AimTargetIndex = AimTargetCount;
    if (AimTargetIndex > AimTargetCount)
        AimTargetIndex = 1;
}

/*
 * AimCycleTarget   [$1aa22]
 * Moves by step (+1, -1, 0) in the list of targets, skipping the party's
 * side when stepping, and slides the cursor from the previous target.
 * Returns the new target (the previous one, or the aimer, when the entry
 * has no combatant on the map).
 */
struct Player *AimCycleTarget(int16_t step, struct Player *aimer)
{
    int8_t dir = (int8_t)step;
    uint8_t found;
    struct Player *c, *result;

    SavedAttackTarget = AIM_ENTRY_COMBATANT();
    if (SavedAttackTarget == NULL)
        SavedAttackTarget = aimer;
    if (AimTargetCount < 1)
        QuitGame();
    AimPrevX = (int8_t)AIM_ENTRY_POS().x;
    AimPrevY = (int8_t)AIM_ENTRY_POS().y;
    step_index(dir);
    c = AIM_ENTRY_COMBATANT();
    if (dir != 0 && c->combat_side != SIDE_MONSTERS) {
        found = 0;
        for (LoopCounter = 0; LoopCounter < (int16_t)AimTargetCount && !found; LoopCounter++) {
            if (c->combat_side != SIDE_PARTY) {
                found = 1;
            } else {
                step_index(dir);
                c = AIM_ENTRY_COMBATANT();
            }
        }
    }

    c = AIM_ENTRY_COMBATANT();
    AimTargetX = (int8_t)AIM_ENTRY_POS().x;
    AimTargetY = (int8_t)AIM_ENTRY_POS().y;
    if (c == NULL || AimTargetX < 0 || AimTargetY < 0) {
        result = SavedAttackTarget;
        AimTargetX = AimPrevX;
        AimTargetY = AimPrevY;
    } else {
        result = c;
        AnimateMissile(AimPrevX, AimPrevY, AimTargetX, AimTargetY, 1, 0);
        AimPrevX = AimTargetX;
        AimPrevY = AimTargetY;
    }
    return result;
}

/*
 * BuildAimTargetList   [$1ac50]
 * The combatants in sight of the aimer that it may attack, in the order
 * FindInArea found them; the current entry is its current target (the
 * first entry when that is not in the list).  AimTarget is set to it (the
 * target entry highlighted when it is not the aimer).
 */
void BuildAimTargetList(struct Player *aimer)
{
    uint8_t i, size;
    struct Player *c;
    int8_t x, y;

    AimTargetIndex = 1;
    size = CombatantSize(aimer);
    y = CombatantY(aimer);
    x = CombatantX(aimer);
    FindInArea(x, y, 0xff, FACING_ANY, size);
    AimTargetCount = 0;
    for (i = 1; i <= AreaCount; i++) {
        c = COMBATANT(AreaFound[i - 1].combatant);
        if (CanAttack(aimer, c, 0)) {
            AimTargetCount++;
            AimTargets[AimTargetCount] = AreaFound[i - 1];
            if (aimer->turn->target == c)
                AimTargetIndex = AimTargetCount;
        }
    }
    AimTarget = AimCycleTarget(0, aimer);
    if (AimTarget != aimer)
        MenuSelection = AIM_CENTER;
}

/* the target is taken: fill sel, attack it in attack mode, and recentre
 * the view when nothing was done */
static void take_target(struct Player *aimer, int16_t mode, uint8_t *done, struct TargetSel *sel,
                        int8_t x, int8_t y)
{
    if (AimTarget != NULL)
        sel->target = AimTarget;
    else
        sel->target = NULL;
    *done = 1;
    if ((uint8_t)mode == AIM_FOR_ATTACK)
        AimSelectTarget(aimer, AimTarget, (uint8_t)mode, done, sel);
    if (!*done) {
        Combatants.map->cursor_mark = 0;
        CenterView(x, y, 0, DIR_NONE);
    }
}

/*
 * AimCursor   [$1ad2a]
 * The player aims from `aimer' (range $FF: the weapon's range): mode
 * AIM_FOR_SPELL just chooses the target, AIM_FOR_ATTACK attacks it.
 * *done: a target was taken (attack: the turn is over); sel: the target.
 */
void AimCursor(struct Player *aimer, int16_t range, int16_t mode, int16_t square_ok,
               int16_t combatant_ok, uint8_t *done, struct TargetSel *sel)
{
    uint8_t finished;
    int8_t can_target;          /* TargetMenu output */
    int8_t chosen;              /* TargetMenu output */
    int8_t x, y;              /* square aimed at */
    int8_t old_x, old_y;

    MenuSelection = 1;
    AimPendingKey = 0;
    CopyMissileFrame(0x1e, 0, 0, 0);
    SetMem(sel, sizeof(struct TargetSel), 0);
    *done = 0;
    AimRange = (uint8_t)range;
    if (AimRange == 0xff) {
        if (aimer->readied[RD_WEAPON] != NULL)
            AimRange = ItemTypes[aimer->readied[RD_WEAPON]->type].range;
        else
            AimRange = 1;
    }
    if (AimRange == 0 || AimRange == 0xff)
        AimRange = 1;
    y = CombatantY(aimer);
    x = CombatantX(aimer);
    RedrawCombatCell(x, y);
    BuildAimTargetList(aimer);
    x = CombatantX(AimTarget);
    y = CombatantY(AimTarget);
    can_target = 1;
    AimCycleStep = 0;
    finished = 0;

    while (!finished) {
        AimKey = (uint8_t)AimMenu(aimer, AimTarget, AimRange, (uint8_t)mode, (int8_t)square_ok,
                                (int8_t)combatant_ok, can_target, x, y);
        if (SpecialChoiceFlag && AimKey == KEY_ESC) {
            AimKey = AIM_EXIT;
            SpecialChoiceFlag = 0;
        }
        if (!SpecialChoiceFlag) {
            switch (AimKey) {
            case AIM_NEXT:
                can_target = 1;
                AimTarget = AimCycleTarget(1, aimer);
                x = CombatantX(AimTarget);
                y = CombatantY(AimTarget);
                break;
            case AIM_PREV:
                can_target = 1;
                AimTarget = AimCycleTarget(-1, aimer);
                x = CombatantX(AimTarget);
                y = CombatantY(AimTarget);
                break;
            case AIM_MANUAL:
                TargetMenu(aimer, AimTarget, AimRange, (uint8_t)mode, (int8_t)square_ok,
                           (int8_t)combatant_ok, &can_target, &chosen, sel, x, y);
                if (chosen) {
                    AimTarget = sel->target;
                    x = (int8_t)sel->x;
                    y = (int8_t)sel->y;
                } else {
                    can_target = 1;
                }
                if (can_target && chosen) {
                    AimKey = AIM_TARGET;
                    finished = 1;
                    MenuSelection = AIM_CENTER;
                    take_target(aimer, mode, done, sel, x, y);
                } else if (aimer != NULL && !chosen) {
                    RedrawCombatPanel = 1;
                    ShowCombatantPanel(aimer);
                }
                MenuSelection = AIM_TARGET;
                break;
            case AIM_TARGET:
                sel->x = x;
                sel->y = y;
                take_target(aimer, mode, done, sel, x, y);
                finished = 1;
                break;
            case AIM_CENTER:
                Combatants.map->cursor_mark = 1;
                Combatants.map->cursor_shape = 1;
                CenterView(x, y, 0, DIR_NONE);
                Combatants.map->cursor_mark = 0;
                AimCycleStep = 0;
                break;
            case AIM_EXIT:
                finished = 1;
                break;
            }
        } else if (AimKey == KEYPAD(8) || AimKey == KEYPAD(4) || AimKey == KEYPAD(2) ||
                   AimKey == KEYPAD(6) || AimKey == KEYPAD(7) || AimKey == KEYPAD(5) ||
                   AimKey == KEYPAD(1) || AimKey == KEYPAD(3)) {
            /* a keypad key starts manual aiming with that step */
            AimPendingKey = AimKey;
            TargetMenu(aimer, AimTarget, AimRange, (uint8_t)mode, (int8_t)square_ok,
                       (int8_t)combatant_ok, &can_target, &chosen, sel, x, y);
            if (chosen) {
                AimTarget = sel->target;
                x = (int8_t)sel->x;
                y = (int8_t)sel->y;
            } else {
                can_target = 1;
            }
            if (can_target && chosen) {
                AimKey = AIM_TARGET;
                finished = 1;
                MenuSelection = AIM_CENTER;
                take_target(aimer, mode, done, sel, x, y);
            } else {
                MenuSelection = AIM_TARGET;
            }
        }

        old_y = CombatantY(AimTarget);
        old_x = CombatantX(AimTarget);
        RedrawCombatCell(old_x, old_y);
        AimTarget = AimCycleTarget(AimCycleStep, aimer);
        if (AimTarget != NULL &&
            (AimKey == AIM_NEXT || AimKey == AIM_PREV || AimKey == AIM_TARGET)) {
            x = CombatantX(AimTarget);
            y = CombatantY(AimTarget);
        }
    }
    if ((uint8_t)mode)
        ClearMenuLine();
}

/*
 * AiPickTarget   [$1b224]
 * Keeps the combatant's target if it is still a valid enemy (unless
 * force_new), otherwise picks one at random among those within range
 * that it may attack; a second pass looks past the other combatants
 * (and with retry_any takes anyone found then).  True if it has a target.
 * The candidates are tried in turn from a random one (the Krynn games
 * make up to 20 random draws), but after one is dropped the scan starts
 * again from the first (sic): those after the dropped one may never be
 * tried, and a target that could be attacked is missed.
 */
int8_t AiPickTarget(struct Player *pl, int16_t range, int16_t retry_any, int16_t force_new,
                  int16_t same_side_ok)
{
    int8_t allies = (int8_t)same_side_ok;
    uint8_t second_pass = 0, found = 0, last_pass = 0;
    uint8_t count, left, pick;
#ifdef POD_FIX_BUGS
    uint8_t i;
#endif
    struct Player *target;

    target = pl->turn->target;
    if ((int8_t)force_new ||
        (target != NULL && (target->combat_side == pl->combat_side || !target->active ||
                       !CanAttack(pl, target, allies))))
        pl->turn->target = NULL;
    if (pl->turn->target != NULL)
        found = 1;

    while (!found && !last_pass) {
        last_pass = second_pass;
        if (second_pass && !(int8_t)force_new)
            Combatants.map->sight_through = 1;
        count = CombatantsNear(pl, (uint8_t)range, allies);
        if (count != 0)
            pick = (uint8_t)RollDice(1, count);
        left = count;
        while (left != 0 && !found && count != 0) {
            left--;
            if (NEAR_INDEX(pick) != 0) {
                target = COMBATANT(NEAR_INDEX(pick));
                if (((int8_t)retry_any && Combatants.map->sight_through) ||
                    CanAttack(pl, target, allies)) {
                    found = 1;
                    pl->turn->target = target;
                } else {
                    /* drop it; give up when nobody is left */
                    NEAR_INDEX(pick) = 0;
#ifdef POD_FIX_BUGS
                    /* fix: look with another index, so that the scan goes
                     * on after the one dropped */
                    for (i = 1; i <= count; i++) {
                        if (NEAR_INDEX(i) != 0)
                            found = 1;
                    }
#else
                    /* sic: pick is the loop index, so the scan starts again
                     * from the first one, and the last ones may never be
                     * tried */
                    for (pick = 1; pick <= count; pick++) {
                        if (NEAR_INDEX(pick) != 0)
                            found = 1;
                    }
#endif
                    if (found)
                        found = 0;
                    else
                        count = 0;
                }
            }
            if (!found) {
                pick++;
                if (pick > count)
                    pick = 1;
            }
        }
        if (!second_pass)
            second_pass = 1;
    }
    Combatants.map->sight_through = 0;
    return (int8_t)found;
}

/*
 * GodsIntervene   [$1b3b4]
 * Ctrl-X: when the third word of the command line is the cheat word, all
 * the opponents die.  Returns 1 then, 0 otherwise.
 */
int8_t GodsIntervene(void)
{
    struct Player *pl;

    if (CompareStrings(GetProgramArg(CHEAT_ARG), CheatCode) != 0)
        return 0;
    ShowStatus(MsgGodsIntervene);
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->combat_side == SIDE_MONSTERS) {
            pl->active = 0;
            pl->status = STATUS_DEAD;
            CombatantPos[(uint8_t)CombatantIndex(pl)].shape = 0;
        }
        ResetCombatTurn(pl);
    }
    CenterView(Combatants.map->view_x + 3, Combatants.map->view_y + 3, 0xff, DIR_NONE);
    return 1;
}

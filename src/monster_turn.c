/* monster_turn.c - module m16f84 ($16F84-$1747C) of the original program.
 *
 * The turn of a combatant moved by the computer: it walks while fleeing,
 * then attacks its target when it is in reach (and in sight for missile
 * weapons), otherwise picks someone close, or a new target to walk to;
 * with nothing to do it guards or ends the turn.  Also the keys the
 * player can press while the computer plays (magic on/off, Ctrl-X, space
 * to take back control of the party).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

/* combat state (DATA hunk) */
extern uint8_t MonsterTurnScratch;       /* $76966 cleared at the start of the turn (not read) */

extern __far char MsgMagicOn[];         /* $17468 */
extern __far char MsgMagicOff[];        /* $17471 */

#define INIT_TURN_OVER     20   /* CombatTurn.initiative: the turn is given up */
#define MAX_AI_ROUNDS      20   /* rounds of the loop before giving up */

/* the target is not (or no longer) in the fight; the host does not follow
 * a NULL target into low memory as the 68000 does (phase 5: the demo
 * crashed here) */
#ifdef POD_HOST
#define TARGET_GONE(t)     ((t) == NULL || !(t)->active)
#else
#define TARGET_GONE(t)     (!(t)->active)
#endif


/*
 * MonsterTurn   [$16f84]
 * Plays the turn of a combatant under computer control.  Returns non zero
 * when the turn is over.
 */
int8_t MonsterTurn(struct Player *mon)
{
    uint8_t tries;              /* rounds of the main loop */
    uint8_t going;              /* the turn goes on */
    uint8_t done;               /* nothing more to do in this round */
    uint8_t reach;              /* reach of the readied weapon (1 melee) */
    uint8_t near_count, pick;
    struct Player *target;
    int8_t target_x, target_y;  /* in: target square; out: where the sight stops */
    uint16_t distance;           /* in: reach; out: distance seen */
    int8_t my_x, my_y;
    uint8_t facing;
    struct Item *ammo;

    LastMoveDirection = DIR_NONE;
    MonsterBlockedSteps = 0;
    MonsterTurnScratch = 0;
    tries = 0;
    going = 1;
    done = 0;
    TriggerEvent(EVENT_AI_TURN, &mon);
    if (mon->combat_side == SIDE_PARTY && BandageDying(1))
        mon->turn->initiative = 0;      /* a party member bandaged a friend */
    if (mon->turn->initiative == 0)
        going = 0;

    while (!done && going) {
        if (mon->turn->fleeing) {
            while (mon->turn->movement_left != 0 && mon->turn->initiative > 0 &&
                   mon->turn->initiative < INIT_TURN_OVER)
                MonsterMove(mon);
        }
        if (mon->turn->initiative == 0 || mon->turn->initiative == INIT_TURN_OVER)
            going = 0;
        else
            done = 0;
        if (done || !going)
            continue;

        if (++tries > MAX_AI_ROUNDS) {
            done = 1;
            going = !MonsterEndTurn(mon);
        }

        /* can it hit its target from here?  (A target on the party's side
         * is dropped, so for the monsters this never succeeds and they
         * always go on to pick someone near; the Krynn games have the same
         * test.)  The reach is the range of the weapon (the Krynn games
         * use the range less one, here and in AimCursor). */
        AiCanAttack = 0;
        reach = 1;
        if (mon->readied[RD_WEAPON] != NULL)
            reach = ItemTypes[mon->readied[RD_WEAPON]->type].range;
        if (reach == 0 || reach == 0xff)
            reach = 1;
        target = mon->turn->target;
        /* sic: NULL after MonsterMove gave up a blocked walk (the third
         * blocked step clears the target but leaves the turn going): the
         * test then reads low memory; target stays NULL either way */
#ifdef POD_FIX_BUGS
        /* fix: drop the target only when it is on the combatant's own side */
        if (TARGET_GONE(target) || target->combat_side == mon->combat_side)
            target = NULL;
#else
        if (TARGET_GONE(target) || target->combat_side == SIDE_PARTY)
            target = NULL;
#endif
        if (target != NULL && CanAttack(mon, target, 0)) {
            target_x = CombatantX(target);
            target_y = CombatantY(target);
            distance = reach;
            Combatants.map->sight_through = 0;
            my_y = CombatantY(mon);
            my_x = CombatantX(mon);
            if (LineOfSight(my_x, my_y, &target_x, &target_y,
                            &distance) &&
                (distance >> 1) <= reach)
                AiCanAttack = 1;
        }

        if (!AiCanAttack) {
            near_count = CombatantsNear(mon, reach, 0);
            if (near_count == 0) {
                /* nobody in reach: choose a target and walk toward it */
                if (AiPickTarget(mon, 0xff, 0, 0, 0)) {
                    MonsterMove(mon);
                    if (mon->turn->spell != 0)
                        going = 0;
                } else {
                    done = MonsterEndTurn(mon);
                }
            } else {
                pick = (uint8_t)RollDice(1, near_count);
                target = NEAR_COMBATANT(pick);
                if (HasRangedWeapon(mon) && !IsThrowingWeaponReadied(mon) &&
                    CombatantsNear(mon, 1, 0) > 0) {
                    /* a bow with enemies next to it: change weapon */
                    AiReadyBestWeapon(mon, mon->turn->target);
                    done = 1;
                } else if (CombatantDistance(mon, target) == 1 || CanAttack(mon, target, 0)) {
                    AiCanAttack = 1;
                }
            }
        }

        if (AiCanAttack) {
            facing = DirectionToward(mon, target);
            my_y = CombatantY(mon);
            my_x = CombatantX(mon);
            CenterView(my_x, my_y, 2, facing);
        }
        if (AiCanAttack) {
            if (CombatSweep(mon, target)) {
                done = ResetCombatTurn(mon);
            } else {
                RecordAttack(mon, target);
                ammo = NULL;
                if (HasRangedWeapon(mon)) {
                    AiCanAttack = GetAmmunition(mon, &ammo);
                    if (IsThrowingWeaponReadied(mon) && CombatantDistance(mon, target) == 1)
                        ammo = NULL;    /* next to the target: strikes with it */
                }
                AttackTarget(mon, target, 0, ammo, &done);
                if (done)
                    going = 0;
                else if (!target->active)
                    done = 1;
            }
        }
    }
    return (int8_t)!going;
}

/*
 * MonsterEndTurn   [$17372]
 * Ends the turn: a combatant that can still fight in melee stands guard,
 * the others (helpless, with a missile weapon, without initiative) pass.
 */
int8_t MonsterEndTurn(struct Player *mon)
{
    ClearMessageArea();
    if (IsHelpless(mon) || HasRangedWeapon(mon) || mon->turn->initiative == 0)
        return ResetCombatTurn(mon);
    return CombatGuard(mon);
}

/*
 * CheckCombatHotkeys   [$173c0]
 * Keys read while the computer plays: Return switches the computer's
 * spell casting on and off, Ctrl-X calls the gods, space gives the
 * controls of the party back to the player (and ends the turn of this
 * combatant when it is one of them).  Returns non zero in that case.
 */
int8_t CheckCombatHotkeys(struct Player *mon)
{
    uint8_t stop = 0;
    struct Player *pl;

    if (PollKey()) {
        switch ((uint8_t)ReadGameKey()) {
        case KEY_RETURN:
            MagicOn = !MagicOn;
            if (MagicOn)
                ShowStatus(MsgMagicOn);
            else
                ShowStatus(MsgMagicOff);
            break;
        case KEY_CTRL('X'):
            GodsIntervene();
            break;
        case KEY_SPACE:
            for (pl = PartyList; pl != NULL; pl = pl->next) {
                if (pl->control < CONTROL_NPC && pl->status != STATUS_ANIMATED)
                    pl->auto_control = 0;
            }
            if (!mon->auto_control) {
                mon->turn->initiative = INIT_TURN_OVER;
                stop = 1;
            }
            break;
        }
    }
    FlushKeys();
    return (int8_t)stop;
}

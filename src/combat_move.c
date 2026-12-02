/* combat_move.c - module m142c4 ($142C4-$146A4) of the original program.
 *
 * "Move" in the combat menu: the member walks one square at a time with
 * the keypad; walking into an enemy attacks him, walking off the map
 * flees.  Esc puts him back where he started, with his movement points.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

extern __far char FmtMoveLeft[];        /* $14684 "%s%2d" */
extern __far char MsgMoveAttack[];      /* $1468A */

extern struct CombatantTable Combatants; /* $75E2A */
extern struct CombatTile CombatTileInfo[]; /* $71C3A */
extern uint8_t *TextLeaveCombat;          /* $733FE question: leave the combat (flee)? */
extern uint8_t *TextNoMovementLeft;       /* $73402 status: not enough movement */
extern uint8_t *MoveMenuText;             /* $7354A entries of the move menu */
extern void CheckCombatantInCloud(struct Player *pl, int16_t p2, int16_t p3);  /* assembler */

#define IMPASSABLE       0xff

#define NO_DIRECTION     8
#define NO_KEY           0xff
#define KEY_CTRL(c)      ((c) & 0x1f)

#define MENU_MODE_MOVING 4

/* the combatant goes back to the square and facing he started from, with
 * all his movement points */
static void undo_move(struct Player *pl, uint8_t movement, uint8_t facing, uint8_t x, uint8_t y,
                      uint8_t *done)
{
    int8_t cx, cy;

    pl->turn->movement_left = movement;
    DrawCombatCellAt(0, 0, (uint8_t)CombatantIndex(pl));
    *done = !PlaceCombatant(pl, x, y, 0);
    cy = CombatantY(pl);
    cx = CombatantX(pl);
    CenterView(cx, cy, 0, 8);
    pl->turn->facing = facing;
}

/*
 * CombatMove   [$142c4]
 * key is the menu answer that started the move (a keypad key, or $FF to
 * ask for one).  Ends on Esc, on 0 (Exit), on ctrl-A / ctrl-M or when
 * *done (the turn is over).  Fewer than 2 movement points left (one
 * square) count as none.
 */
void CombatMove(struct Player *pl, int16_t key_word, uint8_t *done)
{
    uint8_t start_movement = pl->turn->movement_left;
    uint8_t start_facing = pl->turn->facing;
    uint8_t start_x;
    uint8_t key = (uint8_t)key_word;
    uint8_t dir;
    /* the outputs of ProbeCombatStep and the starting row, in the order
     * of the original frame (the test writes a word at each output) */
    struct {
        uint8_t unused;
        uint8_t tile;
        uint8_t occupant;
        uint8_t start_y;
    } probe;
    uint8_t cost;
    int16_t rel_y, rel_x;
    char title[40];

    start_x = CombatantX(pl);
    probe.start_y = CombatantY(pl);
    *done = 0;
    dir = NO_DIRECTION;
    while (!*done && key != 0 && key != KEY_CTRL('A') && key != KEY_CTRL('M')) {
        if (key == NO_KEY) {
            FormatTo((int32_t)title, (int32_t)FmtMoveLeft, (int32_t)MsgMoveAttack,
                     (int16_t)(pl->turn->movement_left / 2));
            rel_y = (int8_t)CombatantY(pl) - Combatants.map->view_y;
            rel_x = (int8_t)CombatantX(pl) - Combatants.map->view_x;
            SetMenuMode(MENU_MODE_MOVING);
            MenuInitEntries(1);
            key = CombatMenuChoice((int32_t)title, (int32_t)MoveMenuText, 1, 0, rel_y, rel_x);
        }
        dir = NO_DIRECTION;
        if (SpecialChoiceFlag) {
            switch (key) {
            case KEY_ESC:
                undo_move(pl, start_movement, start_facing, start_x, probe.start_y, done);
                dir = NO_DIRECTION;
                key = 0;
                SpecialChoiceFlag = 0;
                break;
            case KEYPAD(1): dir = 1; break;
            case KEYPAD(2): dir = 2; break;
            case KEYPAD(3): dir = 3; break;
            case KEYPAD(4): dir = 4; break;
            case KEYPAD(5): dir = 5; break;
            case KEYPAD(6): dir = 6; break;
            case KEYPAD(7): dir = 7; break;
            case KEYPAD(8): dir = 0; break;
            default:        dir = NO_DIRECTION; break;
            }
        } else if (key == 0) {
            /* Exit: the move is cancelled */
            undo_move(pl, start_movement, start_facing, start_x, probe.start_y, done);
            dir = NO_DIRECTION;
        }

        if (dir < NO_DIRECTION) {
            CenterOnCombatant(pl, dir, 0, 0);
            ProbeCombatStep(pl, dir, &probe.occupant, &probe.tile, &probe.unused);
            if (probe.occupant > 0) {
                AttackByMoving(pl, COMBATANT(probe.occupant), done);
            } else if (probe.tile == 0) {
                /* off the map */
                if (AskYesNo(TextLeaveCombat)) {
                    *done = CombatFlee(pl);
                } else {
                    *done = 0;
                    key = NO_KEY;
                }
            } else {
                /* a diagonal step costs half as much again */
                if (IsOdd(dir))
                    cost = CombatTileInfo[probe.tile].move_cost * 3;
                else
                    cost = CombatTileInfo[probe.tile].move_cost * 2;
                if (CombatTileInfo[probe.tile].move_cost == IMPASSABLE)
                    cost = IMPASSABLE;
                if (cost > pl->turn->movement_left) {
                    ShowStatus((int32_t)TextNoMovementLeft);
                } else {
                    CombatAttacks(pl, dir);
                    if (!pl->active) {
                        *done = ResetCombatTurn(pl);
                    } else {
                        if (pl->turn->movement_left > 0)
                            CombatStep(pl, dir);
                        if (!pl->active)
                            *done = ResetCombatTurn(pl);
                        CheckCombatantInCloud(pl, 0, 0);
                        if (IsHelpless(pl) || !pl->active)
                            *done = ResetCombatTurn(pl);
                    }
                }
            }
        }
        if (SpecialChoiceFlag)
            key = NO_KEY;
    }
    if (pl->turn->movement_left < 2)
        pl->turn->movement_left = 0;
}

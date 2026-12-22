/* target_menu.c - module m1a40a ($1A40A-$1AA22) of the original program.
 *
 * Choosing a target on the combat map: taking the combatant aimed at (and
 * attacking it, with a confirmation for an ally), or moving a cursor
 * square by square with the keypad (or the mouse) to any square in sight
 * and range, also onto the bodies lying on the ground.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern char *TargetMenuText;                   /* $73552 entries: take the square, centre the view,
                                                  exit */

extern __far char FmtRangeTab[];        /* $1AA1C */


/*
 * AimSelectTarget   [$1a40a]
 * Takes `target' as the target in sel (and centres the view); in attack
 * mode, after a confirmation for an ally, the aimer attacks it (a
 * throwing weapon strikes in melee next to the target).  *done: chosen
 * (attack: the attacker's turn is over); sel cleared otherwise.  The
 * Krynn games try a sweep (CombatSweep) before the attack; Pools of
 * Darkness has lost the call with the sweep attacks (see
 * PrepareCombatTurn).
 */
void AimSelectTarget(struct Player *aimer, struct Player *target, int16_t mode, uint8_t *done,
                     struct TargetSel *sel)
{
    struct Item *ammo = NULL;

    *done = 1;
    if ((uint8_t)mode == AIM_FOR_ATTACK && !ConfirmAttack(aimer, target))
        *done = 0;
    if (!*done) {
        SetMem(sel, sizeof(struct TargetSel), 0);
        return;
    }
    sel->target = target;
    sel->x = CombatantX(target);
    sel->y = CombatantY(target);
    Combatants.map->cursor_mark = 0;
    CenterView(Combatants.map->view_x + 3, Combatants.map->view_y + 3, VIEW_MARGIN, DIR_NONE);
    if ((uint8_t)mode == AIM_FOR_ATTACK) {
#ifdef POD_FIX_BUGS
        /* fix: with the sweep attacks set again (PrepareCombatTurn), a
         * fighter sweeps the weak creatures around, as in the Krynn games */
        if (CombatSweep(aimer, target)) {
            *done = ResetCombatTurn(aimer);
            return;
        }
#endif
        RecordAttack(aimer, target);
        if (HasRangedWeapon(aimer) && GetAmmunition(aimer, &ammo) &&
            IsThrowingWeaponReadied(aimer) && CombatantDistance(aimer, target) == 1)
            ammo = NULL;
        AttackTarget(aimer, target, 0, ammo, done);
    }
}

/*
 * TargetMenu   [$1a518]
 * Manual aiming from `aimer', the cursor starting on `start': the keypad
 * moves it, space (or MANUAL_CENTER) centres the view, MANUAL_TARGET (or
 * Return, or a click on the target) takes the square and who is there,
 * MANUAL_EXIT or Esc gives up.  *can_target: the square under the cursor
 * may be taken (in sight and range, not a wall; a combatant when
 * combatant_ok and it may be attacked, an empty square when square_ok);
 * *chosen and sel: the choice.
 */
void TargetMenu(struct Player *aimer, struct Player *start, int16_t range, int16_t attacking,
                int16_t square_ok, int16_t combatant_ok, int8_t *can_target, int8_t *chosen,
                struct TargetSel *sel, int16_t unused1, int16_t unused2)
{
    int8_t x, y;
    uint8_t key, dir;
    uint8_t occupant, terrain;          /* CombatMapCell outputs */
    uint16_t distance;
    int8_t sight_x, sight_y;            /* LineOfSight outputs, not used */
    int8_t from_x, from_y;
    uint8_t body, count;
    struct Player *who;
    struct Item *ammo;

    SetMem(sel, sizeof(struct TargetSel), 0);
    x = CombatantX(start);
    y = CombatantY(start);
    TargetCursorX = x;
    TargetCursorY = y;
    key = NO_CHOICE;
    dir = DIR_NONE;
    *chosen = 0;
    Combatants.map->cursor_mark = 1;
    Combatants.map->cursor_shape = 1;
    MouseMovedCursor = 0;

    while ((key != MANUAL_TARGET && key != MANUAL_EXIT) || MouseMovedCursor) {
        /* move the cursor */
        if (!MouseMovedCursor) {
            CenterView(x, y, VIEW_MARGIN, dir);
            x += DirDX[dir];
            y += DirDY[dir];
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (x > MAP_WIDTH - 1) x = MAP_WIDTH - 1;
            if (y > MAP_HEIGHT - 1) y = MAP_HEIGHT - 1;
        } else {
            x = (int8_t)TargetCursorX;
            y = (int8_t)TargetCursorY;
        }
        CombatMapCell(x, y, &occupant, &terrain);
        FlushKeys();

        /* in sight? */
        distance = 0xff;
        *can_target = 0;
        sight_x = x;
        sight_y = y;
        TargetCursorX = x;
        TargetCursorY = y;
        from_y = CombatantY(aimer);
        from_x = CombatantX(aimer);
        if (LineOfSight(from_x, from_y, &sight_x, &sight_y, &distance)) {
            *can_target = 1;
            if ((int8_t)attacking)
                PrintAt(0, MESSAGE_ROW, COLOUR_NORMAL, 0,
                        FormatText(FmtRangeTab, AimRangeLabel, distance >> 1));
        } else if ((int8_t)attacking) {
            ClearMenuLine();
        }
        distance >>= 1;

        /* who is there: a combatant, or a body on the ground */
        who = NULL;
        if (*can_target) {
            if (occupant != 0) {
                who = COMBATANT(occupant);
            } else if (terrain == CELL_BODY || terrain == CELL_STONE_BODY) {
                for (body = 1; body <= BodyCount; body++) {
                    if (Bodies[body].x == x && Bodies[body].y == y)
                        who = Bodies[body].pl;
                }
            }
        }
        if (who != NULL) {
            RedrawCombatPanel = 1;
            ShowCombatantPanel(who);
        } else {
            ClearTextArea(PANEL_LEFT, 1, BOX_RIGHT, 0x15);
        }

        if (distance > (uint8_t)range || CombatTileInfo[terrain].move_cost == IMPASSABLE)
            *can_target = 0;
        if (who != NULL) {
            if (!CanAttack(aimer, who, 1) || !(int8_t)combatant_ok)
                *can_target = 0;
            if ((int8_t)attacking == 1) {
                if (aimer == who || (occupant == 0 && terrain == CELL_BODY)) {
                    *can_target = 0;
                } else if (HasRangedWeapon(aimer)) {
                    if (!GetAmmunition(aimer, &ammo))
                        *can_target = 0;
                    else if (CombatantsNear(aimer, 1, 0) && !IsThrowingWeaponReadied(aimer))
                        *can_target = 0;
                }
            }
        } else if (!(int8_t)square_ok) {
            *can_target = 0;
        }

        /* the menu */
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        count = 0;
        if (*can_target) {
            MenuInitEntries(2);
        } else {
            MenuAddEntry(MANUAL_CENTER, &count);
            MenuAddEntry(MANUAL_EXIT, &count);
        }
        SetMenuMode(MENU_MODE_AIM);
        MouseMovedCursor = 0;
        MouseChoseTarget = 0;
        if (AimPendingKey == 0) {
            key = TargetMenuChoice(AimMenuTitle, TargetMenuText, 1, 0);
        } else {
            key = (uint8_t)AimPendingKey;
            AimPendingKey = 0;
        }
        if (MouseMovedCursor)
            continue;
        if (MouseChoseTarget || (SpecialChoiceFlag && key == KEY_RETURN)) {
            SpecialChoiceFlag = 0;
            key = MANUAL_TARGET;
            MouseChoseTarget = 0;
        }

        if (SpecialChoiceFlag) {
            /* keys */
            switch (key) {
            case KEY_ESC:
                RedrawCombatCell(x, y);
                SetMem(sel, sizeof(struct TargetSel), 0);
                *chosen = 0;
                key = MANUAL_EXIT;
                break;
            case KEY_SPACE:
                CenterView(x, y, 0, DIR_NONE);
                dir = DIR_NONE;
                break;
            case KEYPAD(1): dir = 1; break;
            case KEYPAD(2): dir = 2; break;
            case KEYPAD(3): dir = 3; break;
            case KEYPAD(4): dir = 4; break;
            case KEYPAD(5): dir = 5; break;
            case KEYPAD(6): dir = 6; break;
            case KEYPAD(7): dir = 7; break;
            case KEYPAD(8): dir = 0; break;
            default:        dir = DIR_NONE; break;
            }
        } else {
            switch (key) {
            case MANUAL_TARGET:
                *chosen = 1;
                sel->x = x;
                sel->y = y;
                if (who != NULL)
                    sel->target = who;
                else
                    sel->target = NULL;
                Combatants.map->cursor_mark = 0;
                RedrawCombatCell(x, y);
                ActionDone = 0;
                break;
            case MANUAL_CENTER:
                CenterView(x, y, 0, DIR_NONE);
                dir = DIR_NONE;
                break;
            case MANUAL_EXIT:
                RedrawCombatCell(x, y);
                SetMem(sel, sizeof(struct TargetSel), 0);
                *chosen = 0;
                break;
            default:
                dir = DIR_NONE;
                break;
            }
        }
    }
}

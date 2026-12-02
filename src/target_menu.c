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

extern union CombatantIndex Combatants; /* $75E2A */
extern struct Body Bodies[];            /* $768F6 */
extern uint8_t BodyCount;                 /* $768FE */
extern int8_t DirDX[];                    /* $71C2C step of a direction */
extern int8_t DirDY[];                    /* $71C35 */
extern struct TerrainInfo CombatTileInfo[]; /* $71C3A */
extern uint8_t RedrawCombatPanel;         /* $75E26 */
extern uint8_t CombatMenuAnswered;                 /* $75E29 cleared when a target is chosen */
extern int16_t TargetCursorX;              /* $76D46 cursor square (the mouse may move it) */
extern int16_t TargetCursorY;              /* $76D48 */
extern uint8_t MouseMovedCursor;                 /* $76D4A the mouse moved the cursor */
extern uint8_t MouseChoseTarget;                 /* $76D4B the mouse chose the target */
extern int16_t AimPendingKey;                  /* $76D4C key waiting from the mouse (low byte), 0 none */
extern char *AimRangeLabel;                 /* $733F2 label of the range */
extern char *AimMenuTitle;                 /* $734BE title of the menu */
extern uint8_t *TargetMenuText;                /* $73552 entries Target, Center, Exit */

extern __far char FmtRangeTab[];        /* $1AA1C */

#define MAP_MAX_X         49
#define MAP_MAX_Y         24
#define TERRAIN_WALL      0xff
#define TERRAIN_BODY      0x1e            /* a body lies here */
#define TERRAIN_BODY_GONE 0x1f            /* a body that cannot be attacked */

#define DIR_NONE          8
#define MENU_MODE_TARGET  5               /* SetMenuMode */
#define KEY_RETURN        '\r'
#define KEY_SPACE         ' '

/*
 * AimSelectTarget   [$1a40a]
 * Takes `target' as the target in sel (and centres the view); in attack
 * mode, after a confirmation for an ally, the aimer attacks it (a
 * throwing weapon strikes in melee next to the target).  *done: chosen
 * (attack: the attacker's turn is over); sel cleared otherwise.
 */
void AimSelectTarget(struct Player *aimer, struct Player *target, int16_t mode, int8_t *done,
                     struct TargetSel *sel)
{
    struct Item *ammo = NULL;

    *done = 1;
    if ((uint8_t)mode == AIM_FOR_ATTACK && !ConfirmAttack(aimer, target))
        *done = 0;
    if (!*done) {
        SetMem((uint8_t *)sel, sizeof(struct TargetSel), 0);
        return;
    }
    sel->target = target;
    sel->x = CombatantX(target);
    sel->y = CombatantY(target);
    Combatants.map->cursor_mark = 0;
    CenterView(Combatants.map->view_x + 3, Combatants.map->view_y + 3, 3, DIR_NONE);
    if ((uint8_t)mode == AIM_FOR_ATTACK) {
        RecordAttack(aimer, target);
        if (HasRangedWeapon(aimer) && GetAmmunition(aimer, (uint8_t *)&ammo) &&
            IsThrowingWeaponReadied(aimer) && CombatantDistance(aimer, target) == 1)
            ammo = NULL;
        AttackTarget(aimer, target, 0, ammo, done);
    }
}

/*
 * TargetMenu   [$1a518]
 * Manual aiming from `aimer', the cursor starting on `start': the keypad
 * moves it, space centres the view, Target takes the square (and who is
 * there), Exit or Esc gives up.  *can_target: the square under the cursor
 * may be taken (in sight and range, not a wall; a combatant when
 * combatant_ok and it may be attacked, an empty square when square_ok);
 * *chosen and sel: the choice.
 */
void TargetMenu(struct Player *aimer, struct Player *start, int16_t range, int16_t attacking,
                int16_t square_ok, int16_t combatant_ok, uint8_t *can_target, uint8_t *chosen,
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

    SetMem((uint8_t *)sel, sizeof(struct TargetSel), 0);
    x = CombatantX(start);
    y = CombatantY(start);
    TargetCursorX = x;
    TargetCursorY = y;
    key = 0xff;
    dir = DIR_NONE;
    *chosen = 0;
    Combatants.map->cursor_mark = 1;
    Combatants.map->cursor_shape = 1;
    MouseMovedCursor = 0;

    while ((key != MANUAL_TARGET && key != MANUAL_EXIT) || MouseMovedCursor) {
        /* move the cursor */
        if (!MouseMovedCursor) {
            CenterView(x, y, 3, dir);
            x += DirDX[dir];
            y += DirDY[dir];
            if (x < 0) x = 0;
            if (y < 0) y = 0;
            if (x > MAP_MAX_X) x = MAP_MAX_X;
            if (y > MAP_MAX_Y) y = MAP_MAX_Y;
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
        if (LineOfSight(from_x, from_y, (uint8_t *)&sight_x, (int32_t)&sight_y, (uint8_t *)&distance)) {
            *can_target = 1;
            if ((int8_t)attacking)
                PrintAt(0, 0x17, 10, 0, FormatText((int32_t)FmtRangeTab, AimRangeLabel, distance >> 1));
        } else if ((int8_t)attacking) {
            ClearMenuLine();
        }
        distance >>= 1;

        /* who is there: a combatant, or a body on the ground */
        who = NULL;
        if (*can_target) {
            if (occupant != 0) {
                who = Combatants.by_index[occupant];
            } else if (terrain == TERRAIN_BODY_GONE || terrain == TERRAIN_BODY) {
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
            ClearTextArea(0x17, 1, 0x26, 0x15);
        }

        if (distance > (uint8_t)range || CombatTileInfo[terrain].move_cost == TERRAIN_WALL)
            *can_target = 0;
        if (who != NULL) {
            if (!CanAttack(aimer, who, 1) || !(int8_t)combatant_ok)
                *can_target = 0;
            if ((int8_t)attacking == 1) {
                if (aimer == who || (occupant == 0 && terrain == TERRAIN_BODY_GONE)) {
                    *can_target = 0;
                } else if (HasRangedWeapon(aimer)) {
                    if (!GetAmmunition(aimer, (uint8_t *)&ammo))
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
        SetMenuMode(MENU_MODE_TARGET);
        MouseMovedCursor = 0;
        MouseChoseTarget = 0;
        if (AimPendingKey == 0) {
            key = TargetMenuChoice((int32_t)AimMenuTitle, (int32_t)TargetMenuText, 1, 0);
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
                SetMem((uint8_t *)sel, sizeof(struct TargetSel), 0);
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
                CombatMenuAnswered = 0;
                break;
            case MANUAL_CENTER:
                CenterView(x, y, 0, DIR_NONE);
                dir = DIR_NONE;
                break;
            case MANUAL_EXIT:
                RedrawCombatCell(x, y);
                SetMem((uint8_t *)sel, sizeof(struct TargetSel), 0);
                *chosen = 0;
                break;
            default:
                dir = DIR_NONE;
                break;
            }
        }
    }
}

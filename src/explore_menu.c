/* explore_menu.c - module m3c81c ($3C81C-$3CFC4) of the original program.
 *
 * Moving around: the step forward in an area (16 x 16 squares, wrapping
 * at the edges) and on the overland map, and the menu of the exploring
 * screen (Move, Area, Cast, View, Encamp, Search, Look) with the keypad
 * keys that turn the party or move it.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D2  2

extern uint8_t GameMode;                /* $75B12 */
extern int8_t  PartyX, PartyY;          /* $75F20 position in the area */
extern uint8_t PartyFacing;             /* $75F22 0..7 (north, north-east, ...) */
extern uint8_t WallAhead;               /* $75F23 */
extern uint8_t SquareFlagsHere;         /* $75F24 */
extern int8_t  DirDX[8], DirDY[8];      /* $71C2C step of each facing */
extern uint8_t AreaViewMode;            /* the area map is shown instead of the 3D view */
extern uint8_t BackdropChanged;
extern char  CheatCode[];               /* program argument that shows any area map */
extern uint16_t EclPC;                  /* next instruction of the area script */
extern uint16_t EclEntryAfterStep;      /* where the script goes after a step */
extern uint8_t CombatMenuAnswered;            /* the party took a step */
extern uint8_t ScreenRedrawn;               /* a step forward was tried */
extern uint8_t MenuHasKeys;             /* the menu has the keyboard (Esc: the keypad moves) */
extern uint8_t TextAreaClear;           /* the text area is clear */
extern char *MsgNotHere;                /* "... not here" */
extern char *ExploreMenuText;           /* menu: Move Area Cast View Encamp Search Look */
#define AREA_LAST       15              /* last row/column of an area */
#define OVERLAND_LAST_X 37
#define OVERLAND_LAST_Y 14
#define SKIP_STEP       0xff            /* GameVars.skip_next_step */
#define SOUND_STEP      11

/* GameVars.flags */
#define FLAG_SEARCHING  0x01
#define FLAG_LOOKING    0x02

enum { EXPLORE_MOVE, EXPLORE_AREA, EXPLORE_CAST, EXPLORE_VIEW, EXPLORE_ENCAMP,
       EXPLORE_SEARCH, EXPLORE_LOOK };

/*
 * FUN_3c81c   [$3c81c]
 * An empty function; nothing calls it.
 */
void FUN_3c81c(void)
{
}

/*
 * MoveForward   [$3c81e]
 * The keypad step in the menu: when the party can move, a step out of
 * the area puts it on the edge and sets GameVars->left_area (the step
 * itself is made later by DoMoveForward).
 */
void MoveForward(void)
{
    int16_t x = PartyX, y = PartyY;
    uint16_t facing = PartyFacing;

    GameVars->left_area = 0;
    if (!CanMove(x, y, facing))
        return;
    x += DirDX[facing];
    y += DirDY[facing];
    if (x > AREA_LAST) {
        PartyX = AREA_LAST;
        GameVars->left_area = 1;
    }
    if (x < 0) {
        PartyX = 0;
        GameVars->left_area = 1;
    }
    if (y > AREA_LAST) {
        PartyY = AREA_LAST;
        GameVars->left_area = 1;
    }
    if (y < 0) {
        PartyY = 0;
        GameVars->left_area = 1;
    }
}

/*
 * WalkForward   [$3c8c0]
 * One step in the area (wrapping round at the edges); a minute passes,
 * two when searching.
 */
void WalkForward(void)
{
    PlaySound(SOUND_STEP);
    WaitMillis(50);
    PartyX += DirDX[PartyFacing];
    PartyY += DirDY[PartyFacing];
    if (PartyX < 0)
        PartyX = AREA_LAST;
    if (PartyX > AREA_LAST)
        PartyX = 0;
    if (PartyY < 0)
        PartyY = AREA_LAST;
    if (PartyY > AREA_LAST)
        PartyY = 0;
    WallAhead = WallType(PartyX, PartyY, PartyFacing);
    SquareFlagsHere = SquareFlags(PartyX, PartyY);
    if (GameVars->flags & FLAG_SEARCHING)
        AdvanceTime(1, 2);
    else
        AdvanceTime(1, 1);
}

/* MoveOverland [$3c992] stays in assembler: one case of the test (21) behaves differently
 * already in the original image (it calls DrawOverlandParty and faults),
 * the same failure the generated C had
 * The C below is equivalent and documents it; enable it once the
 * test can compare it. */
#if 0
/*
 * MoveOverland (kept in assembler)   [$3c992]
 * One step on the overland map (no wrapping); twelve time units pass.
 */
void MoveOverland(void)
{
    int8_t x, y;

    EraseOverlandParty();
    GameVars->overland_prev_x = GameVars->overland_x;
    GameVars->overland_prev_y = GameVars->overland_y;
    x = (int8_t)(GameVars->overland_x + DirDX[PartyFacing]);
    y = (int8_t)(GameVars->overland_y + DirDY[PartyFacing]);
    if (x < 0)
        x = 0;
    if (x > OVERLAND_LAST_X)
        x = OVERLAND_LAST_X;
    if (y < 0)
        y = 0;
    if (y > OVERLAND_LAST_Y)
        y = OVERLAND_LAST_Y;
    GameVars->overland_x = x;
    GameVars->overland_y = y;
    DrawOverlandParty();
    AdvanceTime(12, 3);
}
#endif

/* turns the party by the given eighths and redraws the view */
static void turn_party(uint8_t eighths)
{
    PartyFacing = (PartyFacing + eighths) % 8;
    WallAhead = WallType(PartyX, PartyY, PartyFacing);
    Draw3DView(PartyX, PartyY, PartyFacing);
    ShowPositionLine();
}

/* the overland map: only "Encamp"; with Esc the keypad sets the
 * direction of the next step */
static uint8_t overland_menu(uint8_t *highlight, uint8_t choice)
{
    uint8_t count;
    int8_t done = 0;

    do {
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
        if (!MenuHasKeys) {
            count = 0;
            MenuAddEntry(EXPLORE_ENCAMP, &count);
            MenuSelection = *highlight;
            choice = OverlandMenuChoice((int32_t)EmptyTextPtr, (int32_t)ExploreMenuText, 1, 0,
                                        GameVars->overland_y, GameVars->overland_x);
            *highlight = MenuSelection;
            if (!SpecialChoiceFlag) {
                if (choice == EXPLORE_MOVE) {
                    ClearStatusLine();
                    MenuHasKeys = 1;
                } else if (choice == EXPLORE_ENCAMP) {
                    done = 1;
                }
            }
        } else {
            count = 0;
            SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
            MenuAddEntry(EXPLORE_ENCAMP, &count);
            MenuSelection = *highlight;
            choice = OverlandMenuChoice((int32_t)EmptyTextPtr, (int32_t)ExploreMenuText, 1, 0,
                                        GameVars->overland_y, GameVars->overland_x);
            *highlight = MenuSelection;
            if (!SpecialChoiceFlag) {
                if (choice == EXPLORE_ENCAMP)
                    done = 1;
            } else {
                done = 1;
                switch (choice) {
                case KEY_ESC:   MenuHasKeys = 0; break;
                case KEYPAD(1): PartyFacing = 1; break;
                case KEYPAD(2): PartyFacing = 2; break;
                case KEYPAD(3): PartyFacing = 3; break;
                case KEYPAD(4): PartyFacing = 4; break;
                case KEYPAD(5): PartyFacing = 5; break;
                case KEYPAD(6): PartyFacing = 6; break;
                case KEYPAD(7): PartyFacing = 7; break;
                case KEYPAD(8): PartyFacing = 0; break;
                }
                ShowPositionLine();
            }
        }
    } while (!done);
    return choice;
}

/* the area menu; with Esc the keypad turns the party or steps forward */
static uint8_t area_menu(uint8_t *highlight)
{
    uint8_t choice = 0xff;
    uint8_t count, entry;
    uint8_t view_result;      /* output of CharacterViewMenu, not used */
    int8_t done = 0;

    do {
        count = 0;
        for (entry = EXPLORE_AREA; entry <= EXPLORE_LOOK; entry++)
            MenuAddEntry(entry, &count);
        MenuSelection = *highlight;
        choice = ExploreMenuChoice((int32_t)EmptyTextPtr, (int32_t)ExploreMenuText, 1, 0);
        *highlight = MenuSelection;
        MenuHasKeys = 1;
        if (!SpecialChoiceFlag) {
            switch (choice) {
            case EXPLORE_MOVE:
                ClearStatusLine();
                MenuHasKeys = 1;
                break;
            case EXPLORE_AREA:
                /* the map, unless the area hides it (the cheat code shows it) */
                if (GameVars->hide_coords &&
                    CompareStrings((uint8_t *)GetProgramArg(3), (uint8_t *)CheatCode) != 0) {
                    ShowMessageLine((int32_t)MsgNotHere, 4, 0);
                } else {
                    AreaViewMode = !AreaViewMode;
                    BackdropChanged = 1;
                    Draw3DView(PartyX, PartyY, PartyFacing);
                }
                break;
            case EXPLORE_CAST:
                if (CurrentPlayer->status == STATUS_OKAY)
                    CampCastMenu();
                break;
            case EXPLORE_VIEW:
                CharacterViewMenu(&view_result);
                break;
            case EXPLORE_ENCAMP:
                done = 1;
                break;
            case EXPLORE_SEARCH:
                GameVars->flags ^= FLAG_SEARCHING;
                ShowPositionLine();
                break;
            case EXPLORE_LOOK:
                GameVars->flags |= FLAG_LOOKING;
                ShowPositionLine();
                AdvanceTime(1, 2);
                EclPC = EclEntryAfterStep;
                done = 1;
                break;
            default:
                /* a key that picks another party member */
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
                ShowPositionLine();
                break;
            }
        } else {
            switch (choice) {
            case KEY_ESC:
                MenuHasKeys = 0;
                break;
            case KEYPAD(2):
                turn_party(2);
                choice = 0xff;
                break;
            case KEYPAD(4):
                turn_party(4);
                choice = 0xff;
                break;
            case KEYPAD(6):
                turn_party(6);
                choice = 0xff;
                break;
            case KEYPAD(8):
                MoveForward();
                done = 1;
                ShowPositionLine();
                choice = 0xff;
                break;
            default:
                CyclePartyMember(choice);
                ShowPartyList(CurrentPlayer);
                break;
            }
        }
    } while (!done);
    return choice;
}

/*
 * ExploreMenu   [$3ca36]
 * The menu of the exploring screen (an area or the overland map with the
 * full frame); returns the last answer.  In any other case the original
 * returns what its caller left in register D2 (sic): kept by reading D2.
 */
int8_t ExploreMenu(void)
{
    uint8_t choice = (uint8_t)__builtin_getreg(REG_D2);    /* sic: undefined */
    uint8_t highlight;

    GameVars->skip_next_step = 0;
    highlight = MenuSelection;
    switch (GameMode) {
    case GM_OVERLAND:
        MenuHasKeys = 1;
        if (GameVars->full_frame)
            choice = overland_menu(&highlight, choice);
        break;
    case GM_EXPLORE:
        choice = area_menu(&highlight);
        break;
    }
    if (!TextAreaClear) {
        ClearTextArea(1, 0x11, 0x26, 0x16);
        TextAreaClear = 1;
    }
    return (int8_t)choice;
}

/*
 * DoMoveForward   [$3cf34]
 * The step the adventure loop makes after the menu: on the overland map
 * or in an area (if the way is free), unless a script asked to swallow
 * it.
 */
void DoMoveForward(void)
{
    CombatMenuAnswered = 0;
    switch ((int8_t)GameMode) {
    case GM_OVERLAND:
        if (GameVars->skip_next_step != SKIP_STEP) {
            MoveOverland();
            ShowPositionLine();
        }
        break;
    case GM_EXPLORE:
        if (GameVars->skip_next_step == SKIP_STEP) {
            GameVars->skip_next_step = 0;
        } else {
            ScreenRedrawn = 1;
            if (CanMove(PartyX, PartyY, PartyFacing) == 1) {
                CombatMenuAnswered = 1;
                WalkForward();
            }
            ShowPositionLine();
        }
        break;
    default:
        GameVars->skip_next_step = 0;
        break;
    }
    UnloadPicFile();
}

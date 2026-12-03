/* icon_editor_head.c - module m1c62c ($1C62C-$1CBA4) of the original program.
 *
 * The weak monsters around a fighter (for sweep attacks), the default
 * combat icon of a new character, and the first page of the icon editor:
 * the 14 heads drawn in a grid, the player clicks one (a double click
 * accepts it), "Done" keeps it and "Exit" restores the old head.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern struct CombatantTable Combatants;    /* $75E2A */
extern struct TargetEntry TargetX[];     /* $76C50 FindInArea results (1..AreaCount) */
extern uint8_t AreaCount;                 /* $76D44 results of FindInArea (1-based) */
extern uint8_t NearCombatants[];          /* $7696C combatant indexes for CombatSweep */
extern uint8_t ModifyingNewCharacter;     /* $749C0 the character being edited is a new one */
extern uint8_t IconEditorMode;            /* $749B2 page of the icon editor (0 main) */
extern int16_t  HeadGridLastCell;          /* $749A2 cell of the grid clicked last */
extern int16_t  IconGridClickX;            /* $749A8 where the grid was clicked last */
extern int16_t  IconGridClickY;            /* $749A6 */
extern uint8_t SavedIconHead;             /* $76E77 head before the choice (also: head of cell 0) */
extern int16_t  HeadGridRow;               /* $76E78 cell clicked */
extern int16_t  HeadGridCol;               /* $76E7A */

extern __far char HeadDoneText[];       /* $1CB9E */
extern __far char HeadExitText[];       /* $1CBA3 */

#define AREA_INDEX(i)    (TargetX[i].combatant)
#define SWEEP_INDEX(i)   (NearCombatants[(i) - 1])

#define RACE_HALFLING    4
#define SEX_FEMALE       1
#define ICON_LARGE       2

/* default heads and bodies (Player.icon_head, icon_body) */
#define HEAD_MAN         0
#define HEAD_HALFLING    3
#define HEAD_MAN_LARGE   5
#define HEAD_WOMAN       7
#define HEAD_WOMAN_LARGE 9
#define BODY_RANGER      1
#define BODY_THIEF       5
#define BODY_CLERIC      0x17
#define BODY_FIGHTER     0x18
#define BODY_MAGE        0x1d

#define HEAD_COUNT       14
#define GRID_LINE        7      /* cells in a line of the head grid */
#define GRID_CELL        12     /* size of a cell */

/* pictures drawn by DrawCombatIcon */
#define ICON_FRAME_CLEAR 0x1e   /* cell frame, not selected */
#define ICON_FRAME_SEL   0x1f   /* cell frame of the choice */
#define ICON_EDITED      0x0f   /* the icon being edited (LoadCharacterIcon) */

/* AddUiGadget takes a list of words and pointers, ended by 0 */
#define ADD_GADGETS      ((void (*)(int16_t, ...))AddUiGadget)
#define G_BUTTON         1      /* x, y, label */
#define G_AREA           5      /* x, y, width, height */
#define G_SET_FLAG(n)    (0x10 + (n))
#define G_HOTKEY         0x20
#define G_HOTKEY2        0x21
#define G_CALLBACK       0x22
#define G_HEIGHT         0x24
#define G_CENTRE         0x1f44 /* virtual coordinate of the centre (see VirtualDistance) */

/*
 * FindSweepTargets   [$1c62c]
 * Combatants within reach of the attacker on the side IsPartySide gives
 * for him; the list of FindInArea is compacted to them and copied for
 * CombatSweep.  Returns how many.
 */
int8_t FindSweepTargets(Player *attacker, int16_t reach)
{
    uint8_t size, count, kept, i, found;
    int8_t x, y;

    size = CombatantSize(attacker);
    y = CombatantY(attacker);
    x = CombatantX(attacker);
    FindInArea(x, y, (uint8_t)reach, 0xff, size);
    count = AreaCount;
    kept = 0;
    if (count != 0) {
        for (i = 1; i <= count; i++) {
            if ((uint8_t)IsPartySide(attacker) == Combatants.combatant[AREA_INDEX(i) - 1]->combat_side) {
                kept++;
                CopyBytes((Player *)&TargetX[i], (Player *)&TargetX[kept], (int16_t)sizeof(struct TargetEntry));
            }
        }
        count = kept;
        AreaCount = kept;
    }
    found = count;
    for (i = 1; i <= count; i++)
        SWEEP_INDEX(i) = AREA_INDEX(i);
    return (int8_t)found;
}

/*
 * UnusedReturn1c70c   [$1c70c]
 * An empty function; nothing calls it.
 */
void UnusedReturn1c70c(void)
{
}

/*
 * DefaultCombatIcon   [$1c70e]
 * The icon a new character starts with: a head for halflings, women and
 * men (small or large), a body for his first class among cleric, ranger,
 * fighter or paladin, magic-user, else thief.
 */
void DefaultCombatIcon(void)
{
    if (CurrentPlayer->race == RACE_HALFLING)
        CurrentPlayer->icon_head = HEAD_HALFLING;
    else if (CurrentPlayer->sex == SEX_FEMALE)
        CurrentPlayer->icon_head = (CurrentPlayer->icon_size == ICON_LARGE) ? HEAD_WOMAN_LARGE : HEAD_WOMAN;
    else
        CurrentPlayer->icon_head = (CurrentPlayer->icon_size == ICON_LARGE) ? HEAD_MAN_LARGE : HEAD_MAN;

    if (CurrentPlayer->level[CL_CLERIC] != 0)
        CurrentPlayer->icon_body = BODY_CLERIC;
    else if (CurrentPlayer->level[CL_RANGER] != 0)
        CurrentPlayer->icon_body = BODY_RANGER;
    else if (CurrentPlayer->level[CL_PALADIN] != 0 || CurrentPlayer->level[CL_FIGHTER] != 0)
        CurrentPlayer->icon_body = BODY_FIGHTER;
    else if (CurrentPlayer->level[CL_MAGE] != 0)
        CurrentPlayer->icon_body = BODY_MAGE;
    else
        CurrentPlayer->icon_body = BODY_THIEF;
}

/*
 * SetModifyingNewCharacter   [$1c7e4]
 */
void SetModifyingNewCharacter(int16_t is_new)
{
    ModifyingNewCharacter = (uint8_t)is_new;
}

/*
 * IsModifyingNewCharacter   [$1c7ec]
 */
int8_t IsModifyingNewCharacter(void)
{
    return (int8_t)ModifyingNewCharacter;
}

/*
 * DrawIconPreview   [$1c7f4]
 * Draws the edited icon at (col, row) in its ready pose, and three
 * columns to the right in its attack pose, each in a cleared frame.
 */
void DrawIconPreview(int16_t col_w, int16_t row_w)
{
    uint8_t col = (uint8_t)col_w;
    uint8_t row = (uint8_t)row_w;

    DrawCombatIcon(col, row - 1000, 0, 0, ICON_FRAME_CLEAR);
    DrawCombatIcon(col + 3, row - 1000, 0, 0, ICON_FRAME_SEL);
    DrawCombatIcon(col, row - 1000, 0, 0, ICON_EDITED);
    DrawCombatIcon(col + 3, row - 1000, 0, 1, ICON_EDITED);
    UpdateScreen();
}

/*
 * IconHeadDoneClick   [$1c884]
 * "Done" of the head page: nothing to do, the head is already set.
 */
void IconHeadDoneClick(void)
{
}

/*
 * CancelIconHeadPick   [$1c886]
 * "Exit" of the head page: the old head comes back.
 */
void CancelIconHeadPick(void)
{
    CurrentPlayer->icon_head = SavedIconHead;
}

/*
 * HeadGridClick   [$1c892]
 * A click in the grid of heads: a new cell becomes the choice (the head
 * of cell n is the n-th after the old one); a second click on the same
 * cell, near the first and quick enough, accepts it.
 */
void HeadGridClick(int16_t gadget, int16_t x, int16_t y)
{
    int16_t grid_row, grid_col;    /* output of VirtualDistance */
    int16_t cell;

    DrawOnFrontScreen(1);
    VirtualDistance(G_CENTRE, G_CENTRE, x, y, (uint8_t *)&grid_row, (uint8_t *)&grid_col);
    HeadGridRow = grid_row / GRID_CELL;
    HeadGridCol = grid_col / GRID_CELL;
    cell = HeadGridRow * GRID_LINE + HeadGridCol;
    if (cell != HeadGridLastCell) {
        /* the old cell loses its frame, the new one gets it */
        DrawCombatIcon(HeadGridLastCell % GRID_LINE, HeadGridLastCell / GRID_LINE, 0, 0, ICON_FRAME_CLEAR);
        LoadCharacterIcon(1);
        DrawCombatIcon(HeadGridLastCell % GRID_LINE, HeadGridLastCell / GRID_LINE, 0, 0, ICON_EDITED);
        DrawCombatIcon(HeadGridCol, HeadGridRow, 0, 0, ICON_FRAME_SEL);
        CurrentPlayer->icon_head = (uint8_t)((int16_t)(SavedIconHead + cell) % HEAD_COUNT);
        LoadCharacterIcon(1);
        DrawCombatIcon(HeadGridCol, HeadGridRow, 0, 0, ICON_EDITED);
    } else if (Abs(x - IconGridClickX) < 5 && Abs(y - IconGridClickY) < 5 && IsDoubleClick()) {
        GadgetMessage(gadget, 0x14);
    }
    IconGridClickX = x;
    IconGridClickY = y;
    HeadGridLastCell = cell;
    UpdateScreen();
}

/*
 * DrawHeadChoices   [$1c9f0]
 * Clears the screen and draws the 14 heads, starting from the current
 * one (selected); after the loop icon_head is back where it started.
 */
void DrawHeadChoices(void)
{
    int16_t i;

    DrawOnFrontScreen(0);
    ClearTextArea(1, 1, 0x26, 0x16);
    DrawCombatFrame();
    UpdateScreen();
    DrawOnFrontScreen(1);
    i = 0;
    do {
        DrawOnFrontScreen(1);
        if (i == 0)
            DrawCombatIcon(0, 0, 0, 0, ICON_FRAME_SEL);
        else
            DrawCombatIcon(i % GRID_LINE, i / GRID_LINE, 0, 0, ICON_FRAME_CLEAR);
        LoadCharacterIcon(1);
        DrawCombatIcon(i % GRID_LINE, i / GRID_LINE, 0, 0, ICON_EDITED);
        UpdateScreen();
        CurrentPlayer->icon_head++;
        if (CurrentPlayer->icon_head > HEAD_COUNT - 1)
            CurrentPlayer->icon_head = 0;
        i++;
    } while (i < HEAD_COUNT);
    FreeCombatIcon(ICON_EDITED);
    UpdateScreen();
}

/*
 * ChooseIconHead   [$1cada]
 * The head page of the icon editor: the grid and the Done (D) and Exit
 * (E, #) buttons, until one of them is used.
 */
void ChooseIconHead(void)
{
    DrawHeadChoices();
    HeadGridRow = 0;
    HeadGridCol = 0;
    IconGridClickX = 0;
    IconGridClickY = 0;
    InvalidateMenuBar();
    BeginGadgets();
    ADD_GADGETS(G_AREA, G_CENTRE, G_CENTRE, 0x18, 0x54,
                    G_CALLBACK, HeadGridClick,
                G_BUTTON, 0x1f9e, G_CENTRE, HeadDoneText,
                    G_SET_FLAG(4), G_HOTKEY, 'D', G_HEIGHT, 4,
                    G_CALLBACK, IconHeadDoneClick, G_SET_FLAG(5),
                G_BUTTON, 0x1f9e, 0x1f58, HeadExitText,
                    G_SET_FLAG(4), G_HOTKEY, 'E', G_HOTKEY2, '#', G_HEIGHT, 4,
                    G_CALLBACK, CancelIconHeadPick, G_SET_FLAG(5),
                0);
    DrawGadgets(1);
    RunGadgets(NULL);
    EndGadgets();
    IconEditorMode = 0;
}

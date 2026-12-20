/* icon_editor_head.c - module m1c62c ($1C62C-$1CBA4) of the original program.
 *
 * The enemies within reach of a fighter (for sweep attacks), the default
 * combat icon of a new character, and the head page of the icon editor:
 * the 14 heads drawn in a grid, the player clicks one (a double click
 * accepts it), done keeps it and exit restores the old head.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern int16_t  HeadGridLastCell;          /* $749A2 cell of the grid clicked last */
extern int16_t  HeadGridRow;               /* $76E78 cell clicked */
extern int16_t  HeadGridCol;               /* $76E7A */

extern __far char HeadDoneText[];       /* $1CB9E */
extern __far char HeadExitText[];       /* $1CBA3 */

#define AREA_INDEX(i)    (AreaFound[(i) - 1].combatant)

#define SEX_FEMALE       1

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
    FindInArea(x, y, (uint8_t)reach, FACING_ANY, size);
    count = AreaCount;
    kept = 0;
    if (count != 0) {
        for (i = 1; i <= count; i++) {
            if ((uint8_t)IsPartySide(attacker) == COMBATANT(AREA_INDEX(i))->combat_side) {
                kept++;
                CopyBytes(&AreaFound[i - 1], &AreaFound[kept - 1], (int16_t)sizeof(struct AreaHit));
            }
        }
        count = kept;
        AreaCount = kept;
    }
    found = count;
    for (i = 1; i <= count; i++)
        NEAR_INDEX(i) = AREA_INDEX(i);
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
        CurrentPlayer->icon_head = (CurrentPlayer->icon_size == ICON_LARGE) ? HEAD_WOMAN_LARGE
                                                                            : HEAD_WOMAN;
    else
        CurrentPlayer->icon_head = (CurrentPlayer->icon_size == ICON_LARGE) ? HEAD_MAN_LARGE
                                                                            : HEAD_MAN;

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
 * Sets the flag that the character being edited is a new one (creation
 * rather than modify or training).
 */
void SetModifyingNewCharacter(int16_t is_new)
{
    ModifyingNewCharacter = (uint8_t)is_new;
}

/*
 * IsModifyingNewCharacter   [$1c7ec]
 * True while the character being edited is a new one.
 */
int8_t IsModifyingNewCharacter(void)
{
    return (int8_t)ModifyingNewCharacter;
}

/*
 * DrawIconPreview   [$1c7f4]
 * Draws the edited icon at (column, row) in its ready pose, in a cleared
 * frame, and three columns to the right in its attack pose, in the
 * selection frame.  The rows are passed less 1000, which DrawCombatIcon
 * adds back.
 */
void DrawIconPreview(int16_t column_word, int16_t row_word)
{
    uint8_t column = (uint8_t)column_word;
    uint8_t row = (uint8_t)row_word;

    DrawCombatIcon(column, row - 1000, 0, 0, ICON_FRAME_CLEAR);
    DrawCombatIcon(column + 3, row - 1000, 0, 0, ICON_FRAME_SEL);
    DrawCombatIcon(column, row - 1000, 0, 0, ICON_EDITED);
    DrawCombatIcon(column + 3, row - 1000, 0, 1, ICON_EDITED);
    UpdateScreen();
}

/*
 * IconHeadDoneClick   [$1c884]
 * The done button of the head page: nothing to do, the head is already set.
 */
void IconHeadDoneClick(void)
{
}

/*
 * CancelIconHeadPick   [$1c886]
 * The exit button of the head page: the old head comes back.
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
void HeadGridClick(int16_t gadget, int16_t y, int16_t x)
{
    int16_t grid_row, grid_col;    /* output of VirtualDistance */
    int16_t cell;

    DrawOnHiddenScreen(1);
    VirtualDistance(G_INSET, G_INSET, y, x, &grid_row, &grid_col);
    HeadGridRow = grid_row / CELL_SIZE;
    HeadGridCol = grid_col / CELL_SIZE;
    cell = HeadGridRow * GRID_LINE + HeadGridCol;
    if (cell != HeadGridLastCell) {
        /* the old cell loses its frame, the new one gets it */
        DrawCombatIcon(HeadGridLastCell % GRID_LINE, HeadGridLastCell / GRID_LINE, 0, 0,
                       ICON_FRAME_CLEAR);
        LoadCharacterIcon(1);
        DrawCombatIcon(HeadGridLastCell % GRID_LINE, HeadGridLastCell / GRID_LINE, 0, 0,
                       ICON_EDITED);
        DrawCombatIcon(HeadGridCol, HeadGridRow, 0, 0, ICON_FRAME_SEL);
        CurrentPlayer->icon_head = (uint8_t)((int16_t)(SavedIconHead + cell) % HEAD_COUNT);
        LoadCharacterIcon(1);
        DrawCombatIcon(HeadGridCol, HeadGridRow, 0, 0, ICON_EDITED);
    } else if (Abs(y - IconGridClickY) < 5 && Abs(x - IconGridClickX) < 5 && IsDoubleClick()) {
        GadgetMessage(gadget, GMSG_SET_FLAG + 4);
    }
    IconGridClickY = y;
    IconGridClickX = x;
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

    DrawOnHiddenScreen(0);
    ClearTextArea(1, 1, BOX_RIGHT, 0x16);
    DrawCombatFrame();
    UpdateScreen();
    DrawOnHiddenScreen(1);
    i = 0;
    do {
        DrawOnHiddenScreen(1);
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
 * The head page of the icon editor: the grid and the done (D) and exit
 * (E, #) buttons, until one of them is used.  Unlike ChooseIconBody it
 * does not reset HeadGridLastCell, which keeps the cell of the last visit.
 */
void ChooseIconHead(void)
{
    DrawHeadChoices();
    HeadGridRow = 0;
    HeadGridCol = 0;
    IconGridClickY = 0;
    IconGridClickX = 0;
    InvalidateMenuBar();
    BeginGadgets();
    AddUiGadget(G_AREA, G_INSET, G_INSET, 0x18, 0x54,
                    G_CALLBACK, HeadGridClick,
                G_BUTTON, BUTTON_ROW, G_INSET, HeadDoneText,
                    G_SET_FLAG(4), G_HOTKEY, 'D', G_WIDTH, 4,
                    G_CALLBACK, IconHeadDoneClick, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1f58, HeadExitText,
                    G_SET_FLAG(4), G_HOTKEY, 'E', G_HOTKEY2, '#', G_WIDTH, 4,
                    G_CALLBACK, CancelIconHeadPick, G_SET_FLAG(5),
                0);
    DrawGadgets(1);
    RunGadgets(NULL);
    EndGadgets();
    IconEditorMode = 0;
}

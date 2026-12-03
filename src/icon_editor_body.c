/* icon_editor_body.c - module m1cba4 ($1CBA4-$1CEF4) of the original program.
 *
 * The body page of the icon editor: the 32 bodies drawn in a grid, the
 * player clicks one (a double click accepts it), "Done" keeps it and
 * "Exit" restores the old body.
 * The module starts with the end of the "Exit" text of the head page
 * ($1CBA4, taken for code by the disassembler: IconEditorBodyTextEnd stays in
 * assembler).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t IconEditorMode;            /* $749B2 page of the icon editor (0 main) */
extern int16_t  BodyGridLastCell;          /* $74992 cell of the body grid clicked last */
extern int16_t  IconGridClickX;            /* $749A8 where the grid was clicked last */
extern int16_t  IconGridClickY;            /* $749A6 */
extern int16_t  IconGridCleared;           /* $749A4 cleared with the body page */
extern uint8_t SavedIconBody;             /* $76E7C body before the choice (also: body of cell 0) */
extern int16_t  BodyGridRow;               /* $76E7E cell clicked */
extern int16_t  BodyGridCol;               /* $76E80 */

extern __far char BodyDoneText[];       /* $1CEEE */
extern __far char BodyExitText[];       /* $1CEF3 */

#define BODY_COUNT       32
#define GRID_LINE        7      /* cells in a line of the grid */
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
 * IconBodyDoneClick   [$1cba8]
 * "Done" of the body page: nothing to do, the body is already set.
 */
void IconBodyDoneClick(void)
{
}

/*
 * CancelIconBodyPick   [$1cbaa]
 * "Exit" of the body page: the old body comes back.
 */
void CancelIconBodyPick(void)
{
    CurrentPlayer->icon_body = SavedIconBody;
}

/*
 * BodyGridClick   [$1cbb6]
 * A click in the grid of bodies: a new cell becomes the choice (the body
 * of cell n is the n-th after the old one); a second click on the same
 * cell, near the first and quick enough, accepts it.
 */
void BodyGridClick(int16_t gadget, int16_t x, int16_t y)
{
    int16_t grid_row, grid_col;    /* output of VirtualDistance */
    int16_t cell;

    DrawOnFrontScreen(1);
    VirtualDistance(G_CENTRE, G_CENTRE, x, y, (uint8_t *)&grid_row, (uint8_t *)&grid_col);
    BodyGridRow = grid_row / GRID_CELL;
    BodyGridCol = grid_col / GRID_CELL;
    cell = BodyGridRow * GRID_LINE + BodyGridCol;
    if (cell != BodyGridLastCell) {
        DrawCombatIcon(BodyGridLastCell % GRID_LINE, BodyGridLastCell / GRID_LINE, 0, 0, ICON_FRAME_CLEAR);
        LoadCharacterIcon(1);
        DrawCombatIcon(BodyGridLastCell % GRID_LINE, BodyGridLastCell / GRID_LINE, 0, 0, ICON_EDITED);
        DrawCombatIcon(BodyGridCol, BodyGridRow, 0, 0, ICON_FRAME_SEL);
        CurrentPlayer->icon_body = (uint8_t)((int16_t)(SavedIconBody + cell) % BODY_COUNT);
        LoadCharacterIcon(1);
        DrawCombatIcon(BodyGridCol, BodyGridRow, 0, 0, ICON_EDITED);
    } else if (Abs(x - IconGridClickX) < 5 && Abs(y - IconGridClickY) < 5 && IsDoubleClick()) {
        GadgetMessage(gadget, 0x14);
    }
    IconGridClickX = x;
    IconGridClickY = y;
    BodyGridLastCell = cell;
    UpdateScreen();
}

/*
 * DrawBodyChoices   [$1cd14]
 * Clears the screen and draws the 32 bodies, starting from the current
 * one (selected); after the loop icon_body is back where it started.
 * The original counts with the global LoopCounter.
 */
void DrawBodyChoices(void)
{
    DrawOnFrontScreen(0);
    ClearTextArea(1, 1, 0x26, 0x16);
    DrawCombatFrame();
    UpdateScreen();
    for (LoopCounter = 0; LoopCounter < BODY_COUNT; LoopCounter++) {
        DrawOnFrontScreen(1);
        if (LoopCounter == 0)
            DrawCombatIcon(0, 0, 0, 0, ICON_FRAME_SEL);
        else
            DrawCombatIcon(LoopCounter % GRID_LINE, LoopCounter / GRID_LINE, 0, 0, ICON_FRAME_CLEAR);
        LoadCharacterIcon(1);
        DrawCombatIcon(LoopCounter % GRID_LINE, LoopCounter / GRID_LINE, 0, 0, ICON_EDITED);
        UpdateScreen();
        CurrentPlayer->icon_body++;
        if (CurrentPlayer->icon_body > BODY_COUNT - 1)
            CurrentPlayer->icon_body = 0;
    }
    FreeCombatIcon(ICON_EDITED);
}

/*
 * ChooseIconBody   [$1ce06]
 * The body page of the icon editor: the grid (two areas) and the Done
 * (D) and Exit (E, #) buttons, until one of them is used.
 */
void ChooseIconBody(void)
{
    DrawBodyChoices();
    BodyGridRow = 0;
    BodyGridCol = 0;
    IconGridClickX = 0;
    IconGridClickY = 0;
    IconGridCleared = 0;
    BodyGridLastCell = 0;
    InvalidateMenuBar();
    BeginGadgets();
    ADD_GADGETS(G_AREA, G_CENTRE, G_CENTRE, 0x30, 0x54,
                    G_CALLBACK, BodyGridClick,
                G_AREA, 0x1f74, G_CENTRE, 0x0c, 0x30,
                    G_CALLBACK, BodyGridClick,
                G_BUTTON, 0x1f9e, G_CENTRE, BodyDoneText,
                    G_SET_FLAG(4), G_HOTKEY, 'D', G_HEIGHT, 4,
                    G_CALLBACK, IconBodyDoneClick, G_SET_FLAG(5),
                G_BUTTON, 0x1f9e, 0x1f58, BodyExitText,
                    G_SET_FLAG(4), G_HOTKEY, 'E', G_HOTKEY2, '#', G_HEIGHT, 4,
                    G_CALLBACK, CancelIconBodyPick, G_SET_FLAG(5),
                0);
    DrawGadgets(1);
    RunGadgets(NULL);
    EndGadgets();
    IconEditorMode = 0;
}

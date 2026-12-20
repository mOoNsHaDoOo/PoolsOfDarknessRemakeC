/* icon_editor.c - module m1cef4 ($1CEF4-$1D5A8) of the original program.
 *
 * The main page of the combat icon editor: the character's data at the
 * top, the icon in its two poses, buttons to step the head and the body
 * (or to pick them from a grid), the size, and a palette to colour the
 * six parts of the icon; the undo entry swaps the character with the copy
 * taken when the editor started.
 * The module starts with the end of the exit label of the body page
 * ($1CEF4, taken for code by the disassembler: IconEditorTextEnd stays in
 * assembler).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern struct PaletteRow IconPaletteColours[4];  /* $70E28 the colour grid */

extern __far char EditorNameFmt[];      /* $1D554 */
extern __far char EditorNpcText[];      /* $1D557 */
extern __far char EditorAgeFmt[];       /* $1D55D */
extern __far char EditorClassFmt[];     /* $1D564 */
extern __far char EditorPoseLabels[];   /* $1D56A */
extern __far char EditorWeaponLabel[];  /* $1D57A */
extern __far char EditorHeadLabel[];    /* $1D582 */
extern __far char EditorHeightLabel[];  /* $1D588 */
extern __far char EditorColoursLabel[]; /* $1D590 */
extern __far char EditorSlotsLabel[];   /* $1D59F */

#define HEAD_LAST        13
#define BODY_LAST        31

/* the colour grid: 4 x 4 squares of 7 units from this corner (row, column) */
#define PALETTE_TOP      0x1f4c
#define PALETTE_LEFT     0x1fb0
#define PALETTE_SQUARE   7

/* redraw the icon after a change */
static void show_icon(void)
{
    LoadCharacterIcon(1);
    DrawIconPreview(1, 2);
}

/*
 * LoadEditedIcon   [$1cef8]
 * Reloads the current character's combat icon with its colours.
 */
void LoadEditedIcon(void)
{
    LoadCharacterIcon(1);
}

/*
 * IconColourSelected   [$1cf04]
 * One of the 12 colour gadgets: part (6 per column) and which colour.
 */
void IconColourSelected(void)
{
    IconColourSlot = (uint16_t)(IconColourChoice - 1) % ICON_PARTS;
    IconColourNibble = (uint16_t)(IconColourChoice - 1) / ICON_PARTS;
}

/*
 * SetIconSize   [$1cf34]
 * The small (1) or large (2) radio button.
 */
void SetIconSize(int16_t gadget, int16_t size)
{
    switch (size) {
    case ICON_SMALL: CurrentPlayer->icon_size = ICON_SMALL; break;
    case ICON_LARGE: CurrentPlayer->icon_size = ICON_LARGE; break;
    }
    show_icon();
}

/*
 * IconEditorDoneClick   [$1cf76]
 * Gadget callback of the button that ends the editor keeping the changes.
 */
void IconEditorDoneClick(void)
{
    IconEditorDone = 1;
}

/*
 * IconEditorExitClick   [$1cf7e]
 * Gadget callback of the button that leaves the editor: ends it and sets
 * EditorCancelled.
 */
void IconEditorExitClick(void)
{
    EditorCancelled = 1;
    IconEditorDone = 1;
}

/*
 * IconEditorUndoClick   [$1cf8c]
 * Swaps the character with the copy of the start of the editor (a
 * second click brings the changes back) and updates the page.
 */
void IconEditorUndoClick(void)
{
    uint8_t *now = (uint8_t *)CurrentPlayer;     /* compared byte by byte */
    uint8_t *before = (uint8_t *)IconUndoBuffer;
    int8_t same = 1;
    int16_t i;

    for (i = 0; i < PLAYER_SIZE; i++) {
        if (now[i] != before[i]) {
            same = 0;
            break;
        }
    }
    if (!same) {
        /* undo: keep the changes in the spare copy */
        MoveMem(CurrentPlayer, IconSpareCopy, PLAYER_SIZE);
        MoveMem(IconUndoBuffer, CurrentPlayer, PLAYER_SIZE);
    } else {
        /* redo: the changes come back */
        MoveMem(IconSpareCopy, CurrentPlayer, PLAYER_SIZE);
        MoveMem(IconUndoBuffer, IconSpareCopy, PLAYER_SIZE);
    }
    EditIconHead = CurrentPlayer->icon_head;
    EditIconBody = CurrentPlayer->icon_body;
    LoadEditedIcon();
    DrawIconPreview(1, 2);
    /* the size radio buttons follow */
    if (CurrentPlayer->icon_size == ICON_LARGE)
        GadgetMessage(0, 4, 2);
    else
        GadgetMessage(0, 4, 1);
    DrawGadgets(1);
}

/*
 * PickIconColour   [$1d06e]
 * A click in the colour grid sets the chosen colour of the chosen part.
 */
void PickIconColour(int16_t gadget, int16_t y, int16_t x)
{
    int16_t rel_y, rel_x;          /* output of VirtualDistance */
    int16_t row, col;
    int16_t colour;
    uint8_t *part;

    VirtualDistance(PALETTE_TOP, PALETTE_LEFT, y, x, &rel_y, &rel_x);
    row = rel_y / PALETTE_SQUARE;
    col = rel_x / PALETTE_SQUARE;
    colour = FindByteIndex(IconColourMap, 15, IconPaletteColours[row].colour[col]);
    part = &CurrentPlayer->icon_colour[IconColourSlot];
    if (IconColourNibble != 0)
        *part = (uint8_t)((*part & 0xf0) | colour);
    else
        *part = (uint8_t)((*part & 0x0f) | (colour << 4));
    show_icon();
}

/*
 * StepIconHead   [$1d150]
 * The head arrows: one step, or three for the double arrows (+-2).
 */
void StepIconHead(int16_t gadget, int16_t step)
{
    if (step == 2)
        step = 3;
    else if (step == -2)
        step = -3;
    if (EditIconHead + step > HEAD_LAST)
        EditIconHead = HEAD_LAST;
    else if (EditIconHead + step < 0)
        EditIconHead = 0;
    else
        EditIconHead += step;
    CurrentPlayer->icon_head = (uint8_t)EditIconHead;
    show_icon();
}

/*
 * StepIconBody   [$1d1b6]
 * The body arrows, as StepIconHead.
 */
void StepIconBody(int16_t gadget, int16_t step)
{
    if (step == 2)
        step = 3;
    else if (step == -2)
        step = -3;
    if (EditIconBody + step > BODY_LAST)
        EditIconBody = BODY_LAST;
    else if (EditIconBody + step < 0)
        EditIconBody = 0;
    else
        EditIconBody += step;
    CurrentPlayer->icon_body = (uint8_t)EditIconBody;
    show_icon();
}

/*
 * IconHeadPickClick   [$1d21c]
 * Opens the head page.
 */
void IconHeadPickClick(void)
{
    ResetDoubleClickTimer();
    SavedIconHead = CurrentPlayer->icon_head;
    IconEditorMode = 1;
}

/*
 * IconBodyPickClick   [$1d232]
 * Opens the body page.
 */
void IconBodyPickClick(void)
{
    ResetDoubleClickTimer();
    SavedIconBody = CurrentPlayer->icon_body;
    IconEditorMode = 2;
}

/*
 * DrawIconEditor   [$1d248]
 * The frame and the picture of the editor; name (and NPC), sex, race,
 * age, alignment, class (a dual-class human: new and old class), the
 * labels and the colour grid.
 */
void DrawIconEditor(void)
{
    char text[81];
    uint8_t col;
    int8_t cls;
    int16_t i, j;

    DrawPlainFrame();
    SetCurrentPicture(NULL);
    DrawResourcePicture(PALETTE_TOP, PALETTE_LEFT, 1, 0x17);
    PrintAt(1, 1, COLOUR_NORMAL, 0, EditorNameFmt, CurrentPlayer->name);
    if (CurrentPlayer->control & CONTROL_NPC)
        PrintAt((int16_t)strlen(CurrentPlayer->name) + 3, 1, COLOUR_NORMAL, 0, EditorNpcText);

    /* line 2: sex, race, age one after the other */
    col = 1;
    strcpy(text, SexNames[(int8_t)CurrentPlayer->sex]);
    PrintAt(col, 2, COLOUR_NORMAL, 0, text);
    col = (uint8_t)((int16_t)strlen(text) + col + 1);
    strcpy(text, RaceNames[(int8_t)CurrentPlayer->race]);
    PrintAt(col, 2, COLOUR_NORMAL, 0, text);
    col = (uint8_t)((int16_t)strlen(text) + col + 1);
    PrintAt(col, 2, COLOUR_NORMAL, 0, FormatText(EditorAgeFmt, CurrentPlayer->age));

    strcpy(text, AlignmentNames[(int8_t)CurrentPlayer->alignment]);
    PrintAt(1, 3, COLOUR_NORMAL, 0, text);

    strcpy(text, ClassNames[(int8_t)CurrentPlayer->char_class]);
    if (CurrentPlayer->race == RACE_HUMAN) {
        /* the first former class that works again (its level below the
         * new one) is added after the current class */
        for (cls = 0; cls <= 6; cls++) {
            if (CurrentPlayer->level_former[cls] != 0 &&
                (uint8_t)DualClassLevel(CurrentPlayer) > CurrentPlayer->level_former[cls]) {
                strcpy(text, FormatText(EditorClassFmt, text, ClassNames[cls]));
                cls = 6;
            }
        }
    }
    PrintAt(1, 4, COLOUR_NORMAL, 0, text);

    PrintAtColour(0x1f69, 0x1f50, EditorTextColour, EditorPoseLabels);
    PrintAtColour(0x1f74, 0x1f48, EditorTextColour, EditorWeaponLabel);
    PrintAtColour(0x1f74, 0x1f6c, EditorTextColour, EditorHeadLabel);
    PrintAtColour(0x1f82, 0x1f82, EditorTextColour, EditorHeightLabel);
    PrintAtColour(0x1f70, 0x1fa4, EditorTextColour, EditorColoursLabel);
    PrintAtColour(0x1f78, 0x1fa4, EditorTextColour, EditorSlotsLabel);

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++)
            FillRect(i * PALETTE_SQUARE + PALETTE_TOP, j * PALETTE_SQUARE + PALETTE_LEFT,
                     i * PALETTE_SQUARE + PALETTE_TOP + PALETTE_SQUARE,
                     j * PALETTE_SQUARE + PALETTE_LEFT + PALETTE_SQUARE,
                     IconPaletteColours[i].colour[j]);
    }
}

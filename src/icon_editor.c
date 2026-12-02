/* icon_editor.c - module m1cef4 ($1CEF4-$1D5A8) of the original program.
 *
 * The main page of the combat icon editor: the character's data at the
 * top, the icon in its two poses, buttons to step the head and the body
 * (or to pick them from a grid), the size, and a palette to colour the
 * six parts of the icon; "Undo" swaps the character with the copy taken
 * when the editor started.
 * The module starts with the end of the "Exit" text of the body page
 * ($1CEF4, taken for code by the disassembler: FUN_1cef4 stays in
 * assembler).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t IconEditorDone;            /* $74994 leave the editor */
extern struct Player *IconSpareCopy;    /* $74996 spare copy of the character (undo) */
extern struct Player *IconUndoBuffer;   /* $7499A the character when the editor started */
extern int16_t  EditorTextColour;          /* $7499E */
extern int16_t  IconColourChoice;          /* $749AC colour gadget chosen (1..12) */
extern uint16_t IconColourSlot;            /* $749AE part of the icon (index of icon_colour) */
extern uint16_t IconColourNibble;          /* $749B0 0: first colour (high nibble), 1: second */
extern uint8_t IconEditorMode;            /* $749B2 page of the editor: 0 main, 1 heads, 2 bodies */
extern uint8_t EditorCancelled;           /* $76E82 "Exit": the changes are dropped */
extern int16_t  EditIconHead;              /* $76E84 head shown */
extern int16_t  EditIconBody;              /* $76E86 body shown */
extern uint8_t SavedIconHead;             /* $76E77 head before the head page */
extern uint8_t SavedIconBody;             /* $76E7C body before the body page */
extern uint8_t IconColourMap[];           /* $7234E icon colour -> palette colour */
extern struct PaletteColumn IconPaletteColours[4];  /* $70E28 the colour grid */
extern char *ClassNames[];              /* $731C2 */
extern char *RaceNames[];               /* $7320A */
extern char *AlignmentNames[];          /* $73226 */
extern char *SexNames[];                /* $7324A */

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

#define PLAYER_SIZE      0x194  /* bytes of a Player record */
#define ICON_PARTS       6      /* icon_colour[] */
#define HEAD_LAST        13
#define BODY_LAST        31
#define ICON_SMALL       1
#define ICON_LARGE       2
#define RACE_HUMAN       5
#define NPC_CONTROL      0x80

/* the colour grid: 4 x 4 squares of 7 units from this corner */
#define PALETTE_X        0x1f4c
#define PALETTE_Y        0x1fb0
#define PALETTE_SQUARE   7

#define TEXT_COLOUR      10

/* redraw the icon after a change */
static void show_icon(void)
{
    LoadCharacterIcon(1);
    DrawIconPreview(1, 2);
}

/*
 * LoadEditedIcon   [$1cef8]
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
 */
void IconEditorDoneClick(void)
{
    IconEditorDone = 1;
}

/*
 * IconEditorExitClick   [$1cf7e]
 */
void IconEditorExitClick(void)
{
    EditorCancelled = 1;
    IconEditorDone = 1;
}

/*
 * The function below is equivalent to the original but stays in assembler:
 * the differential test reads one word past the three arguments of
 * GadgetMessage, and there the original has its caller's stack while
 * SAS/C has the padding word it pushes to keep the stack long-aligned.
 * Enable it when tools/difftest.py stops comparing that word.
 */
#if 0
/*
 * IconEditorUndoClick   (assembler, $1cf8c)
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
        MoveMem((uint8_t *)CurrentPlayer, (uint8_t *)IconSpareCopy, PLAYER_SIZE);
        MoveMem((uint8_t *)IconUndoBuffer, (uint8_t *)CurrentPlayer, PLAYER_SIZE);
    } else {
        /* redo: the changes come back */
        MoveMem((uint8_t *)IconSpareCopy, (uint8_t *)CurrentPlayer, PLAYER_SIZE);
        MoveMem((uint8_t *)IconUndoBuffer, (uint8_t *)IconSpareCopy, PLAYER_SIZE);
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
#endif

/*
 * PickIconColour   [$1d06e]
 * A click in the colour grid sets the chosen colour of the chosen part.
 */
void PickIconColour(int16_t gadget, int16_t x, int16_t y)
{
    int16_t rel_x, rel_y;          /* output of FUN_5a3a4 */
    int16_t col, row;
    int16_t colour;
    uint8_t *part;

    FUN_5a3a4(PALETTE_X, PALETTE_Y, x, y, (uint8_t *)&rel_x, (uint8_t *)&rel_y);
    col = rel_x / PALETTE_SQUARE;
    row = rel_y / PALETTE_SQUARE;
    colour = FindByteIndex(IconColourMap, 15, IconPaletteColours[col].colour[row]);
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
 * age, alignment, class (a dual-class human: old and new class), the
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
    DrawResourcePicture(PALETTE_X, PALETTE_Y, 1, 0x17);
    PrintAt(1, 1, TEXT_COLOUR, 0, (int32_t)EditorNameFmt, CurrentPlayer->name);
    if (CurrentPlayer->control & NPC_CONTROL)
        PrintAt((int16_t)strlen(CurrentPlayer->name) + 3, 1, TEXT_COLOUR, 0, (int32_t)EditorNpcText);

    /* line 2: sex, race, age one after the other */
    col = 1;
    strcpy(text, SexNames[(int8_t)CurrentPlayer->sex]);
    PrintAt(col, 2, TEXT_COLOUR, 0, (int32_t)text);
    col = (uint8_t)((int16_t)strlen(text) + col + 1);
    strcpy(text, RaceNames[(int8_t)CurrentPlayer->race]);
    PrintAt(col, 2, TEXT_COLOUR, 0, (int32_t)text);
    col = (uint8_t)((int16_t)strlen(text) + col + 1);
    PrintAt(col, 2, TEXT_COLOUR, 0, FormatText((int32_t)EditorAgeFmt, CurrentPlayer->age));

    strcpy(text, AlignmentNames[(int8_t)CurrentPlayer->alignment]);
    PrintAt(1, 3, TEXT_COLOUR, 0, (int32_t)text);

    strcpy(text, ClassNames[(int8_t)CurrentPlayer->char_class]);
    if (CurrentPlayer->race == RACE_HUMAN) {
        /* a former class still in use is shown first */
        for (cls = 0; cls <= 6; cls++) {
            if (CurrentPlayer->level_former[cls] != 0 &&
                (uint8_t)DualClassLevel(CurrentPlayer) > CurrentPlayer->level_former[cls]) {
                strcpy(text, (char *)FormatText((int32_t)EditorClassFmt, text, ClassNames[cls]));
                cls = 6;
            }
        }
    }
    PrintAt(1, 4, TEXT_COLOUR, 0, (int32_t)text);

    PrintAtColour(0x1f69, 0x1f50, EditorTextColour, (int32_t)EditorPoseLabels);
    PrintAtColour(0x1f74, 0x1f48, EditorTextColour, (int32_t)EditorWeaponLabel);
    PrintAtColour(0x1f74, 0x1f6c, EditorTextColour, (int32_t)EditorHeadLabel);
    PrintAtColour(0x1f82, 0x1f82, EditorTextColour, (int32_t)EditorHeightLabel);
    PrintAtColour(0x1f70, 0x1fa4, EditorTextColour, (int32_t)EditorColoursLabel);
    PrintAtColour(0x1f78, 0x1fa4, EditorTextColour, (int32_t)EditorSlotsLabel);

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++)
            FillRect(i * PALETTE_SQUARE + PALETTE_X, j * PALETTE_SQUARE + PALETTE_Y,
                     i * PALETTE_SQUARE + PALETTE_X + PALETTE_SQUARE,
                     j * PALETTE_SQUARE + PALETTE_Y + PALETTE_SQUARE, IconPaletteColours[i].colour[j]);
    }
}

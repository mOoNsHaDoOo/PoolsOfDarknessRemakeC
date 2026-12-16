/* icon_editor_main.c - module m1d5a8 ($1D5A8-$1D9A4) of the original program.
 *
 * The main page of the combat icon editor: its gadgets (size, head and
 * body pickers, undo / done / exit, the colour grid, the part and colour
 * radio buttons, the head and body sliders) and the loop that runs them.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  IconSizeChoice;            /* $749AA size radio buttons: 1 short, 2 tall */

/* labels of the gadgets */
extern __far char SizeShortText[];      /* $1D942 */
extern __far char SizeTallText[];       /* $1D949 */
extern __far char BodyPickText[];       /* $1D950 */
extern __far char HeadPickText[];       /* $1D95A */
extern __far char UndoText[];           /* $1D964 */
extern __far char EditorDoneText[];     /* $1D969 */
extern __far char EditorExitText[];     /* $1D96E */
extern __far char ColourButtonText1[];  /* $1D973 the colour buttons have empty labels */
extern __far char ColourButtonText2[];  /* $1D974 */
extern __far char ColourButtonText3[];  /* $1D975 */
extern __far char ColourButtonText4[];  /* $1D976 */
extern __far char ColourButtonText5[];  /* $1D977 */
extern __far char ColourButtonText6[];  /* $1D978 */
extern __far char PartBodyText[];       /* $1D979 */
extern __far char PartArmsText[];       /* $1D980 */
extern __far char PartLegsText[];       /* $1D987 */
extern __far char PartHeadText[];       /* $1D98E */
extern __far char PartShieldText[];     /* $1D995 */
extern __far char PartWeaponText[];     /* $1D99C */



#define PART_X           0x1faa /* colour radio buttons */
#define PART_LABEL_X     0x1fb2
#define SLIDER_IMAGE     0x416

/*
 * IconEditorMain   [$1d5a8]
 * Shows the editor and runs its gadgets until the done or exit button;
 * returns IconEditorDone, or 0 when a picker page was asked for
 * (IconEditorMode).  The colour radio button 4 (the row level with the
 * fourth part label) starts selected, with IconColourSlot 3 but
 * IconColourNibble 1, where IconColourSelected would give 0 for that
 * button: until the player picks a button, the grid sets the other
 * colour of the part than the one the button shows.
 */
int8_t IconEditorMain(void)
{
    IconColourNibble = 1;
    IconColourSlot = 3;
    IconColourChoice = 4;
    EditIconHead = CurrentPlayer->icon_head;
    EditIconBody = CurrentPlayer->icon_body;
    if (CurrentPlayer->icon_size == ICON_LARGE)
        IconSizeChoice = 2;
    else
        IconSizeChoice = 1;
    IconEditorDone = 0;
    EditorTextColour = COLOUR_NORMAL;

    DrawIconEditor();
    LoadEditedIcon();
    DrawIconPreview(1, 2);
    InvalidateMenuBar();
    BeginGadgets();

    /* size: short or tall */
    AddUiGadget(G_RADIO_GROUP, 2, G_CALLBACK, SetIconSize, G_VALUE, &IconSizeChoice,
                G_RADIO, 0x1f88, 0x1f82, SizeShortText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f8c, 0x1f82, SizeTallText, G_COLOUR, EditorTextColour,
                0);
    /* the picker pages */
    AddUiGadget(G_BUTTON, BUTTON_ROW, 0x1f44, BodyPickText, G_HOTKEY, 'B', G_WIDTH, 9,
                    G_CALLBACK, IconBodyPickClick, G_SET_FLAG(5), G_SET_FLAG(4),
                G_BUTTON, BUTTON_ROW, 0x1f6c, HeadPickText, G_HOTKEY, 'H', G_WIDTH, 9,
                    G_CALLBACK, IconHeadPickClick, G_SET_FLAG(5), G_SET_FLAG(4),
                0);
    /* undo, done, exit */
    AddUiGadget(G_BUTTON, BUTTON_ROW, 0x1f94, UndoText, G_HOTKEY, 'U', G_WIDTH, 4,
                    G_CALLBACK, IconEditorUndoClick, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1fa8, EditorDoneText, G_SET_FLAG(4),
                    G_HOTKEY, 'D', G_WIDTH, 4, G_CALLBACK, IconEditorDoneClick, G_SET_FLAG(5),
                G_BUTTON, BUTTON_ROW, 0x1fbc, EditorExitText, G_SET_FLAG(4),
                    G_HOTKEY, 'E', G_HOTKEY2, '#', G_WIDTH, 4,
                    G_CALLBACK, IconEditorExitClick, G_SET_FLAG(5),
                0);
    /* the colour grid and the 12 colour radio buttons (two per part) */
    AddUiGadget(G_AREA, 0x1f4c, 0x1fb0, 0x1c, 0x1c, G_CALLBACK, PickIconColour,
                G_RADIO_GROUP, 12, G_CALLBACK, IconColourSelected, G_VALUE, &IconColourChoice,
                G_RADIO, 0x1f84, PART_X, ColourButtonText1,
                G_RADIO, 0x1f88, PART_X, ColourButtonText2,
                G_RADIO, 0x1f8c, PART_X, ColourButtonText3,
                G_RADIO, 0x1f80, PART_X, ColourButtonText4,
                G_RADIO, 0x1f94, PART_X, ColourButtonText5,
                G_RADIO, 0x1f90, PART_X, ColourButtonText6,
                0);
    AddUiGadget(G_RADIO, 0x1f84, PART_LABEL_X, PartBodyText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f88, PART_LABEL_X, PartArmsText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f8c, PART_LABEL_X, PartLegsText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f80, PART_LABEL_X, PartHeadText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f94, PART_LABEL_X, PartShieldText, G_COLOUR, EditorTextColour,
                G_RADIO, 0x1f90, PART_LABEL_X, PartWeaponText, G_COLOUR, EditorTextColour,
                0);
    /* the body (0..31) and head (0..13) sliders */
    AddUiGadget(G_CUSTOM, SliderHandler, G_POSITION, 0x1f7e, 0x1f50, G_HEIGHT, 0x10,
                    G_WIDTH, 0x20, G_VALUE, &EditIconBody, G_IMAGE, SLIDER_IMAGE,
                    G_CALLBACK, StepIconBody,
                G_CUSTOM, SliderHandler, G_POSITION, 0x1f7e, 0x1f70, G_HEIGHT, 0x10,
                    G_WIDTH, 0x0e, G_VALUE, &EditIconHead, G_IMAGE, SLIDER_IMAGE,
                    G_CALLBACK, StepIconHead,
                0);
    DrawGadgets(1);
    RunGadgets(NULL);
    EndGadgets();
    return (int8_t)IconEditorDone;
}

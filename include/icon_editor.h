/* icon_editor.h - module m1cef4 ($1CEF4-$1D5A8): main page of the combat
 * icon editor and its gadget callbacks.
 * Hand-written interface of src/icon_editor.c. */
#ifndef POD_ICON_EDITOR_H
#define POD_ICON_EDITOR_H

/* Player.icon_size */
#define ICON_SMALL       1
#define ICON_LARGE       2

/* the head and body grids of the editor */
#define GRID_LINE        7      /* cells in a line of the grid */
#define ICON_FRAME_CLEAR 0x1e   /* cell frame, not selected */
#define ICON_FRAME_SEL   0x1f   /* cell frame of the choice */
#define ICON_EDITED      0x0f   /* the icon being edited (LoadCharacterIcon) */

/* IconPaletteColours (DATA $70E28): the 4 x 4 colour grid of the editor,
 * by row (IconPaletteColours[row].colour[column]) */
struct PaletteRow {
    uint16_t colour[4];                 /* screen pen of the square (its index in
                                         * IconColourMap is the icon colour) */
};

void IconEditorTextEnd(void);       /* assembler: the end of a text, not code */
void LoadEditedIcon(void);
void IconColourSelected(void);
void SetIconSize(int16_t gadget, int16_t size);
void IconEditorDoneClick(void);
void IconEditorExitClick(void);
void IconEditorUndoClick(void);
void PickIconColour(int16_t gadget, int16_t y, int16_t x);
void StepIconHead(int16_t gadget, int16_t step);
void StepIconBody(int16_t gadget, int16_t step);
void IconHeadPickClick(void);
void IconBodyPickClick(void);
void DrawIconEditor(void);

#endif

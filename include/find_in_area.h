/* find_in_area.h - module m374d8 ($374D8-$38374): lines and line of sight
 * on the combat map, combatants in an area, menu entries, the button
 * gadget class, status line, Yes/No question, "Press Return".
 * Hand-written interface of src/find_in_area.c. */
#ifndef POD_FIND_IN_AREA_H
#define POD_FIND_IN_AREA_H

#include "pod_shared.h"

#define MAP_WIDTH        50
#define MAP_HEIGHT       25


/* A line from (x0, y0) to (x1, y1), walked one cell at a time by LineStep
 * (LineInit, LineStep and their callers pass it as a byte pointer). */
struct Line {
    int16_t x0, y0;                   /* +$00 start */
    int16_t x1, y1;                   /* +$04 end */
    int16_t error;                    /* +$08 accumulated error (twice the deltas) */
    int16_t dx, dy;                   /* +$0A absolute deltas */
    int16_t x, y;                     /* +$0E current cell */
    int16_t step_x, step_y;           /* +$12 -1, 0 or 1 */
    uint8_t length;                   /* +$16 length so far: 2 per straight step, 3 per diagonal */
    uint8_t direction;                /* +$17 direction of the last step (0..7, 8 none) */
};



/* The stack arguments of InFrontArc and FindInArea, as their workers
 * read them. */
struct ArcArgs {
    int16_t from_x, from_y, to_x, to_y, facing;
};
struct AreaArgs {
    int16_t x, y, range, facing, shape;
};

void EmptyFunction(void);
int16_t SignOf(int16_t n);
void SortAreaResults(void);
void LineInit(struct Line *ln);
int8_t LineStep(struct Line *ln);
int8_t LineOfSight(int16_t from_x, int16_t from_y, int8_t *to_x, int8_t *to_y, uint16_t *distance);
int8_t InFrontArc(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t facing);
void FindInArea(int16_t x, int16_t y, int16_t range, int16_t facing, int16_t shape);
int32_t MenuAddEntry(int16_t entry, uint8_t *count);
void MenuInitEntries(int16_t last);
int32_t ButtonClassProc(Gadget *g, int16_t message, int16_t mouse_x, int16_t mouse_y);
extern __far char FmtButtonKey[];      /* $3815C: data ("%c"), listed as a function */
void InstallButtonClass(void);
int8_t PartyListReclicked(void);
void SetPartyListReclicked(int16_t reclicked);
void SetChosenPlayer(Player *pl);
Player *GetChosenPlayer(void);
void SetTreasurePartyPick(int16_t picked);
int8_t TreasurePartyPicked(void);
struct TextLine *MenuEntryAt(int16_t index, struct TextLine *list);
int16_t MenuLength(struct TextLine *list);
void ClearStatusLine(void);
void ClearMenuLine(void);
void RedrawFrameResetMenu(void);
/* many callers push one more word (0 or 1) that AskYesNo never reads */
int8_t AskYesNo(char *question);
void ShowPressReturn(void);

#endif

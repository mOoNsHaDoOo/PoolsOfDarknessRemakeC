/* find_in_area.h - module m374d8 ($374D8-$38374): lines and line of sight
 * on the combat map, combatants in an area, menu entries, the button
 * gadget class, status line, yes/no question, the prompt to go on.
 * Hand-written interface of src/find_in_area.c. */
#ifndef POD_FIND_IN_AREA_H
#define POD_FIND_IN_AREA_H

#include "pod_shared.h"

/* InFrontArc, FindInArea: facing */
#define FACING_ANY       0xff    /* InFrontArc: any direction */
#define FACING_ALL       8       /* InFrontArc: the whole circle */

/* The stack arguments of InFrontArc and FindInArea, as their workers
 * read them. */
struct ArcArgs {
    int16_t from_x, from_y, to_x, to_y, facing;
};
struct AreaArgs {
    int16_t x, y, range, facing, shape;
};

void FindInAreaStub(void);
int16_t SignOf(int16_t n);
void SortAreaResults(void);
void LineInit(struct Line *ln);
int8_t LineStep(struct Line *ln);
int8_t LineOfSight(int16_t from_x, int16_t from_y, int8_t *to_x, int8_t *to_y, uint16_t *distance);
int8_t InFrontArc(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t facing);
void FindInArea(int16_t x, int16_t y, int16_t range, int16_t facing, int16_t shape);
int32_t MenuAddEntry(int16_t entry, uint8_t *count);
void MenuInitEntries(int16_t last);
int32_t ButtonClassProc(Gadget *g, int16_t message, int16_t mouse_y, int16_t mouse_x);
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

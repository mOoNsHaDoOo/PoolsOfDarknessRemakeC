/* combat_map.h - module m4890a ($4890A-$4A35A): the combat battlefield
 * (cells, view, combatant positions and shapes, bodies, directions), a few
 * game helpers (keyboard, item pool, quitting) and the temple cures of
 * blindness and disease.  Hand-written interface of src/combat_map.c. */
#ifndef POD_COMBAT_MAP_H
#define POD_COMBAT_MAP_H

#include "pod_shared.h"

#define SHAPE_PARTS       6     /* cells of the largest shape */
#define CELL_STONE_BODY  0x1e   /* terrain code of a petrified body */
#define CELL_BODY        0x1f   /* terrain code of a dead body */
#define IMPASSABLE       0xff   /* CombatTile.move_cost: cannot be crossed */

/* SetCombatantFrame, CenterView: the combatant is brought within this many
 * cells of the view centre */
#define VIEW_MARGIN      3

/* clouds on the combat map: terrain codes (third output of ProbeCombatStep),
 * Cloud.kind */
#define CLOUD_BLADE_BARRIER     0x1b
#define CLOUD_CLOUDKILL         0x1c
#define CLOUD_STINKING          0x1d
#define CLOUD_1D6               0x20    /* 1d6 damage */

/* one cell of a shape: offset from the combatant's position (dx < 0: none) */
struct ShapeCellOffset {
    int8_t dx;                  /* columns right of the position */
    int8_t dy;                  /* rows below the position */
};

/* the cells of a shape (ShapeOffsets, DATA $71D56, by combatant size) */
struct Shape {
    struct ShapeCellOffset part[SHAPE_PARTS];
};

void InitHookNop(void);
void SetDemoAborted(int16_t aborted);
int8_t IsDemoAborted(void);
void ClearMem(void *address, int16_t size);
void QuitGame(void);
int8_t ReadGameKey(void);
void FlushKeys(void);
void FlushKeyboard(void);
Item *NewItem(void);
void FreeItem(Item **item_ptr);
void ResetCombatants(void);
int8_t ShapeCell(int16_t shape, int16_t part, int8_t *dx, int8_t *dy);
void UpdateViewPositions(void);
void SelectCombatTileset(void);
void RedrawGroundAt(int16_t x, int16_t y);
void RedrawCombatCell(int16_t x, int16_t y);
void RebuildOccupancy(void);
void CombatMapCell(int16_t x, int16_t y, uint8_t *who, uint8_t *terrain);
void DrawCombatCellAt(int16_t view_x, int16_t view_y, int16_t who);
int8_t InView(int16_t view_x, int16_t view_y);
int8_t CombatantVisible(Player *pl, int16_t whole);
int8_t ScrollViewTo(int16_t x, int16_t y, int16_t margin);
void CenterView(int16_t x, int16_t y, int16_t margin, int16_t dir);
void CenterOnCombatant(Player *pl, int16_t facing, int16_t frame, int16_t erase);
int8_t CombatantX(Player *pl);
int8_t CombatantY(Player *pl);
int8_t CombatantSize(Player *pl);
int16_t CombatantIndex(Player *pl);
void ProbeCombatStep(Player *pl, int16_t dir, uint8_t *occupant, uint8_t *terrain,
                     uint8_t *special);
void CombatantFalls(Player *pl);
int8_t PlaceCombatant(Player *pl, int16_t x, int16_t y, int16_t revive);
void SetCombatantFrame(Player *pl, int16_t margin, int16_t mark);
void ClipCombatView(void);
int8_t CombatCellWithOverlays(int16_t x, int16_t y);
int8_t DirectionBetween(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y);
int8_t DirectionToward(Player *from, Player *to);
void DrawCombatCell(int16_t view_x, int16_t view_y, int16_t map_x, int16_t map_y);
int8_t TempleRefuse(char *message);
void TempleCureBlindness(void);
void TempleCureDisease(void);

#endif

/* draw_combat_icon.h - module m46F32 ($46F32-$47150): combat icons, freeing
 * the combat tileset, loading map icon sets.
 * Hand-written interface of src/draw_combat_icon.c. */
#ifndef POD_DRAW_COMBAT_ICON_H
#define POD_DRAW_COMBAT_ICON_H

#define ICON_SLOTS       0x25   /* CombatIconPic: entries per icon frame */

void DrawCombatIcon(int16_t col, int16_t row, int16_t facing, int16_t frame, int16_t slot);
void FreeCombatTileset(void);
void DrawCombatIconStub(void);
void LoadMapIconSet(int16_t set, int16_t index);

#endif

/* draw_combat_icon.h - module m46F32 ($46F32-$47150): combat icons, freeing
 * the combat tileset, loading map icon sets.
 * Hand-written interface of src/draw_combat_icon.c. */
#ifndef POD_DRAW_COMBAT_ICON_H
#define POD_DRAW_COMBAT_ICON_H

#define ICON_SLOTS       0x25   /* CombatIconPic: entries per icon frame */
#define PARTY_ICON_SLOTS 8      /* icon slots of the party members; the monsters' follow */
#define ICON_SCRATCH     0x94   /* first entry after the icons: used to mirror an icon
                                   (missile frames from MISSILE_FRAME) */

/* the cells of the combat map view (also the grids of the icon editor) */
#define VIEW_ORIGIN      0x1f44 /* virtual position of the top left cell */
#define CELL_SIZE        12     /* a cell, in virtual units (24 pixels) */

void DrawCombatIcon(int16_t col, int16_t row, int16_t facing, int16_t frame, int16_t slot);
void FreeCombatTileset(void);
void DrawCombatIconStub(void);
void LoadMapIconSet(int16_t set, int16_t index);

#endif

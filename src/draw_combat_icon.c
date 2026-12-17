/* draw_combat_icon.c - module m46F32 ($46F32-$47150) of the original program.
 *
 * Drawing a combatant's icon on the combat map (mirrored when he faces
 * left), freeing the combat tileset, loading a set of map icons.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char FmtIconFileOutdoor[];  /* $47140 */
extern __far char FmtIconFileDungeon[];  /* $47148 */

/* draws one part of the icon at (x, y), mirrored for facings 4..7 */
static void draw_part(int16_t x, int16_t y, uint8_t facing, int16_t entry)
{
    if (facing > 3) {
        CopyGlibEntry(CombatIconPic, entry, 0, CombatIconPic, ICON_SCRATCH);
        MirrorPictureFrame(CombatIconPic, ICON_SCRATCH);
        DrawFrameHiddenAt(x, y, ICON_SCRATCH, 1, CombatIconPic);
    } else {
        DrawFrameHiddenAt(x, y, entry, 1, CombatIconPic);
    }
}

/*
 * DrawCombatIcon   [$46f32]
 * Icon of slot (animation frame 0 or 1) at map cell (col, row); a row
 * below -900 is off by 1000.  A large icon has a second part.
 */
void DrawCombatIcon(int16_t col, int16_t row, int16_t facing, int16_t frame, int16_t slot)
{
    int16_t x = col * CELL_SIZE + VIEW_ORIGIN;
    int16_t y;
    int16_t entry = (uint8_t)frame * ICON_SLOTS + (uint8_t)slot;

    if (row < -900)
        row += 1000;
    y = row * CELL_SIZE + VIEW_ORIGIN;
    draw_part(x, y, (uint8_t)facing, entry);
    if (IconIsLarge[(uint8_t)slot])
        draw_part(x, y, (uint8_t)facing, entry + 2 * ICON_SLOTS);
}

/*
 * FreeCombatTileset   [$47076]
 * Frees the picture of the combat map tiles.
 */
void FreeCombatTileset(void)
{
    FreePicture(&CombatTilesetPic);
}

/*
 * DrawCombatIconStub   [$47082]
 * An empty function; nothing calls it.
 */
void DrawCombatIconStub(void)
{
}

/*
 * LoadMapIconSet   [$47084]
 * Loads icon set number set (below 200: from the dungeon files) as icon
 * set index.
 */
void LoadMapIconSet(int16_t set, int16_t index)
{
    char file[14];
    uint8_t set_id = (uint8_t)set;
    uint8_t slot = (uint8_t)index;
    int16_t dungeon;

    if (set_id >= 200) {
        dungeon = 0;
        FormatTo(file, FmtIconFileOutdoor, dungeon);
    } else {
        dungeon = 1;
        FormatTo(file, FmtIconFileDungeon, dungeon);
    }
    MapIconSetIds[slot] = set_id;
    MapIconSetIsDungeon[slot] = dungeon;
    if (!dungeon)
        SetPictureGroup(DISK_1);
    else
        SetPictureGroup(DISK_2);
    LoadPicture(file, set_id, 1, 7, &MapIconSets[slot]);
    if (!dungeon)
        SetPictureGroup(DISK_2);
    FlushKeys();
}

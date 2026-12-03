/* draw_combat_icon.c - module m46F32 ($46F32-$47150) of the original program.
 *
 * Drawing a combatant's icon on the combat map (mirrored when he faces
 * left), freeing the combat tileset, loading a set of map icons.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define ICON_SLOTS     0x25   /* CombatIconPic: entries per icon frame */
#define ICON_SCRATCH   0x94   /* entry used to mirror an icon */
#define SCREEN_ORIGIN  8004   /* DrawFrameFrontAt: coordinates in 1/12 cells */

extern uint8_t *CombatIconPic;             /* $77942 icons of the combatants */
extern uint8_t *CombatTilesetPic;          /* $75CF4 */
extern uint8_t IconIsLarge[];             /* $74FFC icon slot holds a large (2x2) icon */
extern uint16_t MapIconSetIds[];            /* $731B2 picture block of each icon set */
extern uint16_t MapIconSetIsDungeon[];      /* $75022 icon set from the dungeon files */
extern uint8_t *MapIconSets[];             /* $77A5C pictures of the icon sets */

extern __far char FmtIconFileOutdoor[];  /* $47140 */
extern __far char FmtIconFileDungeon[];  /* $47148 */

/* draws one part of the icon at (x, y), mirrored for facings 4..7 */
static void draw_part(int16_t x, int16_t y, uint8_t facing, int16_t entry)
{
    if (facing > 3) {
        CopyGlibEntry(CombatIconPic, entry, 0, CombatIconPic, ICON_SCRATCH);
        MirrorPictureFrame(CombatIconPic, ICON_SCRATCH);
        DrawFrameFrontAt(x, y, ICON_SCRATCH, 1, CombatIconPic);
    } else {
        DrawFrameFrontAt(x, y, entry, 1, CombatIconPic);
    }
}

/*
 * DrawCombatIcon   [$46f32]
 * Icon of slot (animation frame 0 or 1) at map cell (col, row); a row
 * below -900 is off by 1000.  A large icon has a second part.
 */
void DrawCombatIcon(int16_t col, int16_t row, int16_t facing, int16_t frame, int16_t slot)
{
    int16_t x = col * 12 + SCREEN_ORIGIN;
    int16_t y;
    int16_t entry = (uint8_t)frame * ICON_SLOTS + (uint8_t)slot;

    if (row < -900)
        row += 1000;
    y = row * 12 + SCREEN_ORIGIN;
    draw_part(x, y, (uint8_t)facing, entry);
    if (IconIsLarge[(uint8_t)slot])
        draw_part(x, y, (uint8_t)facing, entry + 2 * ICON_SLOTS);
}

/*
 * FreeCombatTileset   [$47076]
 */
void FreeCombatTileset(void)
{
    FreePicture((uint8_t *)&CombatTilesetPic);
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
    uint8_t n = (uint8_t)set;
    uint8_t i = (uint8_t)index;
    int16_t dungeon;

    if (n >= 200) {
        dungeon = 0;
        FormatTo((int32_t)file, (int32_t)FmtIconFileOutdoor, dungeon);
    } else {
        dungeon = 1;
        FormatTo((int32_t)file, (int32_t)FmtIconFileDungeon, dungeon);
    }
    MapIconSetIds[i] = n;
    MapIconSetIsDungeon[i] = dungeon;
    if (!dungeon)
        SetPictureGroup(0x31);
    else
        SetPictureGroup(0x32);
    LoadPicture((uint8_t *)file, n, 1, 7, (uint8_t *)&MapIconSets[i]);
    if (!dungeon)
        SetPictureGroup(0x32);
    FlushKeys();
}

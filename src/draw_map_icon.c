/* draw_map_icon.c - module m47150 ($47150-$47AD2) of the original program.
 *
 * Icons of the overhead map: the icon number selects one of four icon
 * sets, loaded when first needed.  (The rest of the module is text data
 * used through pointers in DATA.)
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define ICON_SETS   4

extern uint16_t MapIconSetIds[];            /* $731B2 picture block of each icon set */
extern uint16_t MapIconSetIsDungeon[];      /* $75022 icon set from the dungeon files */
#define SET_IS_DUNGEON(n)  ((uint8_t)MapIconSetIsDungeon[n])
extern uint8_t *MapIconSets[];             /* $77A5C pictures of the icon sets */
extern uint16_t MapIconSetBase[];           /* $71C1C icon number before the first of set n */
extern uint16_t MapIconSetLast[];           /* $71C24 last icon number of set n */
extern uint8_t PicFileNumber;                  /* $77A73 set while loading an icon set */

/*
 * DrawMapIcon   [$47150]
 * Draws map icon number icon at cell (x, y): over the background when
 * in_front (animation frame frame), else as a plain picture.  Icon 0 is
 * nothing; a set not loaded and without a picture block is skipped.
 */
void DrawMapIcon(int16_t x, int16_t y, int16_t icon, int16_t in_front, int16_t frame)
{
    uint8_t set;
    uint8_t saved;
    int16_t entry;

    for (set = 0; MapIconSetLast[set] < (uint16_t)icon; set++)
        ;
    if (icon == 0 || set >= ICON_SETS)
        return;
    if (MapIconSets[set] == NULL) {
        if ((int16_t)MapIconSetIds[set] < 0)
            return;
        saved = PicFileNumber;
        PicFileNumber = SET_IS_DUNGEON(set);
        LoadMapIconSet(MapIconSetIds[set], set);
        PicFileNumber = saved;
    }
    entry = icon - MapIconSetBase[set] + 1;
    if ((int8_t)in_front)
        DrawFrameFrontAtCell((int8_t)x, (int8_t)y, entry, (uint8_t)frame, MapIconSets[set]);
    else
        DrawPictureFrameAtCell((int8_t)x, (int8_t)y, entry, MapIconSets[set]);
}

/*
 * FreeMapIconSets   [$4724e]
 */
void FreeMapIconSets(void)
{
    int16_t i;

    for (i = 0; i < ICON_SETS; i++)
        FreePicture((uint8_t *)&MapIconSets[i]);
}

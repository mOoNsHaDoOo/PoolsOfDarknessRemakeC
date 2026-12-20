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

#define SET_IS_DUNGEON(n)  ((uint8_t)MapIconSetIsDungeon[n])
extern uint16_t MapIconSetBase[];           /* $71C1C base of set n: an icon is entry icon - base +
                                               1 of its set */
extern uint16_t MapIconSetLast[];           /* $71C24 last icon number of set n */

/*
 * DrawMapIcon   [$47150]
 * Draws map icon number icon at cell (column, row): with to_hidden on the hidden
 * screen, the visible one copied to it first (DrawFrameHiddenAtCell; frame
 * is passed on but not used), else on the drawing buffer.  Icon 0 is
 * nothing; a set not loaded and without a picture block is skipped.
 */
void DrawMapIcon(int16_t column, int16_t row, int16_t icon, int16_t to_hidden, int16_t frame)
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
    if ((int8_t)to_hidden)
        DrawFrameHiddenAtCell((int8_t)column, (int8_t)row, entry, (uint8_t)frame, MapIconSets[set]);
    else
        DrawPictureFrameAtCell((int8_t)column, (int8_t)row, entry, MapIconSets[set]);
}

/*
 * FreeMapIconSets   [$4724e]
 * Frees the pictures of all the map icon sets.
 */
void FreeMapIconSets(void)
{
    int16_t i;

    for (i = 0; i < ICON_SETS; i++)
        FreePicture(&MapIconSets[i]);
}

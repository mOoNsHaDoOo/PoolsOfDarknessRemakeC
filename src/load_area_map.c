/* load_area_map.c - module m4bd9a ($4BD9A-$4BE16) of the original program.
 *
 * Loading the map of an area (GEO files: four planes of 16 x 16 squares).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define LOAD_GROUP_MAPS     0x33
#define AREA_MAP_SIZE       sizeof(struct AreaMap)    /* $400 */

extern struct AreaMap *GeoPlanes;       /* $77D7C */

extern __far char StrGeo[];             /* $4BDF0 name of the map files */
extern __far char MsgGeoLoadError[];    /* $4BDF5 */

/*
 * LoadAreaMap   [$4bd9a]
 * A map of the wrong size ends the game.
 */
void LoadAreaMap(int16_t map)
{
    int16_t size;

    SetLoadGroup(LOAD_GROUP_MAPS);
    LoadDataFile((uint8_t *)StrGeo, 0, 0, (uint8_t)map, (uint8_t *)&size, (uint8_t *)GeoPlanes);
    if (size != AREA_MAP_SIZE) {
        ShowError((int32_t)MsgGeoLoadError);
        QuitGame();
    }
    GameVars->area_map = (uint8_t)map;
}

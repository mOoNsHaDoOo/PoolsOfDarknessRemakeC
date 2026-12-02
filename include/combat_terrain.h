/* combat_terrain.h - module m14846 ($14846-$1585A): the combat map (built
 * from the dungeon walls around the party or generated for the
 * wilderness) and "Quick" in the combat menu.
 * Hand-written interface of src/combat_terrain.c. */
#ifndef POD_COMBAT_TERRAIN_H
#define POD_COMBAT_TERRAIN_H

#include "pod_shared.h"

/* the combat map: Combatants.map ($75E2A) points to it */
#define COMBAT_MAP_W     50
#define COMBAT_MAP_H     25

/* Combatants ($75E2A): the map, then the combatants; combatant number n
 * (from 1, as CombatantPos and the occupancy map count them) is
 * combatant[n - 1] */
#define MAX_COMBATANTS   60
#define COMBATANT(n)     (Combatants.combatant[(n) - 1])

/* the tiles of the combat tileset (CombatTileInfo, $71C3A) */
struct CombatTile {
    uint8_t move_cost;          /* +$00: movement points per half square; $FF impassable */
    uint8_t unknown_1;          /* +$01 */
    uint8_t unknown_2;          /* +$02 */
    uint8_t kind;               /* +$03: kind of ground ($25 open ground) */
};

/* flags of each kind of wilderness terrain (TerrainFlagTable, $70D21) */
struct TerrainFlagTable {
    uint8_t flags[32];
};

/* the locals of CombatBlockNorthEast, laid out as in the original frame
 * (-2, -1): the south-west tile is left unset for some wall codes */
struct NorthEastFrame {
    int8_t  open;               /* -2: the diagonal is open */
    uint8_t south_west;         /* -1 */
};

void CombatQuick(struct Player *pl);
void SetCombatMapTile(int16_t x, int16_t y, int16_t tile);
int8_t OutsideArea(int16_t x, int16_t y, int16_t dir);
int8_t CombatWallBetween(int16_t x, int16_t y, int16_t dir);
void CombatBlockFloorAndWest(void);
void CombatBlockNorthMiddle(void);
void CombatBlockNorthWest(uint8_t *x, uint8_t *y);
void CombatBlockNorthEast(uint8_t *x, uint8_t *y);
void BuildCombatMap(void);
int8_t WildernessTerrainFlags(void);
void PlaceWildStripCrossing(int16_t x, int16_t y, uint8_t *width);
void PlaceWildStrip(void);
void PlaceWildTallObjects(void);
void DecorateWildGround(void);
void PlaceWildGroundTile(int16_t x, int16_t y, int16_t chance1, int16_t chance2, int16_t chance3,
                         int16_t chance4, int16_t chance5);
void GenerateWildernessMap(void);
void LoadCombatBackdrop(void);

#endif

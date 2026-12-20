/* combat_terrain.c - module m14846 ($14846-$1585A) of the original
 * program.
 *
 * The map of a combat.  In a dungeon it is built from the walls around
 * the party: every square of the area within 6 columns and 2 rows is a
 * block of tiles (floor, walls, corners, doors).  In the wilderness it
 * is generated: a river or a road across, trees and rocks, scattered
 * ground tiles, more or less of each by the kind of terrain.
 * Also the quick entry of the combat menu (automatic control).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char DungeonTileset[];     /* $1585A "DungCom1" */
extern __far char WildernessTileset[];  /* $15863 "WildCom1" */

extern int8_t CombatMapOffsetX;           /* $75F1E dungeon square being drawn, from the party */
extern int8_t CombatMapOffsetY;           /* $75F1F */
extern uint8_t TerrainThinningFlags;      /* $70CB0 terrain flags that thin out the tall objects */
extern struct TerrainFlagTable TerrainFlagTable; /* $70D21 */
extern int8_t CombatWallWest;             /* $75F26 walls of the dungeon square being drawn: west */
extern int8_t CombatWallNorth;            /* $75F27 north */
extern int8_t CombatWallEast;             /* $75F28 east */
extern int8_t CombatWallSouth;            /* $75F29 south */
extern uint8_t CombatTerrainKind;         /* $75F2A terrain kind of the wilderness map */

#define MAP_AT(x, y)    (Combatants.map->cell[y][x])
#define TILE_KIND(t)    (CombatTileInfo[t].kind)

/* wall codes (OutsideArea, CombatWallBetween) */
#define WALL_NONE   0
#define WALL_SOLID  1
#define WALL_DOOR   3

/* tiles of the combat map (tileset pictures, see TILE_KIND) */
#define TILE_FLOOR       0x16   /* SetCombatMapTile adds 1 */
#define TILE_GRASS       0x45   /* plain ground of the wilderness */
#define TILE_OPEN        0x25   /* kind: open ground */
#define TILE_STRIP_EDGE  0x34   /* river: bank */
#define TILE_STRIP_MID   0x37   /* river: water */
#define TILE_CROSSING    0x3a   /* ford/bridge across the river */
#define TILE_CROSSING_END 0x3d

/* terrain flags (WildernessTerrainFlags) */
#define TF_ROUGH         0x04
#define TF_WOODED        0x08
#define TF_BUSHES        0x10
#define TF_HILLS         0x20
#define TF_ROCKS         0x40
#define TF_BARREN        0x80

/*
 * CombatQuick   [$14848]
 * The member goes under automatic control; a target on his own side is
 * forgotten.
 */
void CombatQuick(struct Player *pl)
{
    pl->auto_control = 1;
    if (pl->turn->target != NULL && pl->turn->target->combat_side == pl->combat_side)
        pl->turn->target = NULL;
}

/*
 * SetCombatMapTile   [$14880]
 * Tile (x, y) of the 6 x 5 block of the dungeon square being drawn
 * (CombatMapOffsetX/Y from the party); the blocks are staggered, a row of
 * squares further also moves 5 columns.  Outside the map nothing is set.
 */
void SetCombatMapTile(int16_t x, int16_t y, int16_t tile)
{
    int8_t col, row;

    col = (uint8_t)x + CombatMapOffsetY * 5 + CombatMapOffsetX * 6 + 0x15;
    row = (uint8_t)y + CombatMapOffsetY * 5 + 10;
    if (col >= 0 && col < MAP_WIDTH && row >= 0 && row < MAP_HEIGHT)
        MAP_AT(col, row) = (uint8_t)tile + 1;
}

/*
 * OutsideArea   [$1490e]
 * The wall code of side dir of square (x, y): WALL_SOLID where one cannot
 * pass, WALL_DOOR for a passable wall, else WALL_NONE.  Outside the area
 * everything is a wall, except east and west on the row of the party.
 */
int8_t OutsideArea(int16_t x_word, int16_t y_word, int16_t dir_word)
{
    int8_t x = (int8_t)x_word, y = (int8_t)y_word;
    uint8_t dir = (uint8_t)dir_word;

    if (x < 0 || x >= AREA_SIZE || y < 0 || y >= AREA_SIZE) {
        if (y == PartyY && (dir == DIR_EAST || dir == DIR_WEST))
            return WALL_NONE;
        return WALL_SOLID;
    }
    if (!CanMove(x, y, dir))
        return WALL_SOLID;
    if (!WallType(x, y, dir))
        return WALL_NONE;
    return WALL_DOOR;
}

/*
 * CombatWallBetween   [$14994]
 * The wall between square (x, y) and its neighbour in direction dir, as
 * seen from both sides.
 */
int8_t CombatWallBetween(int16_t x_word, int16_t y_word, int16_t dir_word)
{
    int8_t x = (int8_t)x_word, y = (int8_t)y_word;
    uint8_t dir = (uint8_t)dir_word;
    uint8_t back;
    int8_t here, there;

    back = (dir + 4) % 8;
    here = OutsideArea(x, y, dir);
    there = OutsideArea(x + DirDX[dir], y + DirDY[dir], back);
    return (int8_t)(here | there);
}

/*
 * CombatBlockFloorAndWest   [$14a1a]
 * The floor of the block, and the west wall (a wall, or a door).
 */
void CombatBlockFloorAndWest(void)
{
    uint8_t x, y;

    for (y = 2; y <= 4; y++) {
        for (x = 0; x <= 5; x++)
            SetCombatMapTile(x, y, TILE_FLOOR);
    }
    if (CombatWallWest == WALL_SOLID) {
        for (y = 2; y <= 4; y++) {
            SetCombatMapTile(y - 1, y, 4);
            SetCombatMapTile(y, y, 3);
            SetCombatMapTile(y + 1, y, 0xd);
        }
    } else if (CombatWallWest == WALL_DOOR) {
        SetCombatMapTile(1, 2, 8);
        SetCombatMapTile(5, 4, 0);
    }
}

/*
 * CombatBlockNorthMiddle   [$14ad6]
 * The middle of the north side: a wall or floor.
 */
void CombatBlockNorthMiddle(void)
{
    if (CombatWallNorth == WALL_SOLID) {
        SetCombatMapTile(3, 0, 5);
        SetCombatMapTile(4, 0, 5);
        SetCombatMapTile(3, 1, 10);
        SetCombatMapTile(4, 1, 10);
    } else {
        SetCombatMapTile(3, 0, TILE_FLOOR);
        SetCombatMapTile(4, 0, TILE_FLOOR);
        SetCombatMapTile(3, 1, TILE_FLOOR);
        SetCombatMapTile(4, 1, TILE_FLOOR);
    }
}

/*
 * CombatBlockNorthWest   [$14b62]
 * The north-west corner of the block (2 x 2 tiles), from the west and
 * north walls and whether the diagonal is open (no wall north of the
 * west neighbour nor west of the north one).  For a wall code other than
 * 0, 1 or 3 a tile is not chosen and the original passes what its caller
 * left in the register (D3, D5, D7): the same values are read here.
 */
void CombatBlockNorthWest(uint8_t *x, uint8_t *y)
{
    uint8_t north_east = (uint8_t)__builtin_getreg(REG_D7);
    uint8_t south_west = (uint8_t)__builtin_getreg(REG_D3);
    uint8_t south_east = (uint8_t)__builtin_getreg(REG_D5);
    uint8_t north_west = 0;
    int8_t open;

    open = !CombatWallBetween((int8_t)*x, (int8_t)*y - 1, DIR_WEST) &&
           !CombatWallBetween((int8_t)*x - 1, (int8_t)*y, DIR_NORTH);

    switch (CombatWallNorth) {
    case WALL_NONE:
        switch (CombatWallWest) {
        case WALL_NONE:  north_west = TILE_FLOOR; break;
        case WALL_SOLID: north_west = open ? 0 : 0xd; break;
        case WALL_DOOR:  north_west = 0xd; break;
        }
        break;
    case WALL_SOLID:
    case WALL_DOOR:
        if (CombatWallWest == WALL_NONE)
            north_west = open ? 0xf : 5;
        else
            north_west = open ? 0x12 : 2;
        break;
    }
    switch (CombatWallNorth) {
    case WALL_NONE:  north_east = TILE_FLOOR; break;
    case WALL_SOLID: north_east = 5; break;
    case WALL_DOOR:  north_east = 0x11; break;
    }
    switch (CombatWallWest) {
    case WALL_NONE:
        if (CombatWallNorth == WALL_NONE)
            south_west = TILE_FLOOR;
        else
            south_west = open ? 0x10 : 0xa;
        break;
    case WALL_SOLID: south_west = open ? 1 : 3; break;
    case WALL_DOOR:  south_west = open ? 0x14 : 7; break;
    }
    switch (CombatWallWest) {
    case WALL_NONE:
    case WALL_DOOR:
        switch (CombatWallNorth) {
        case WALL_NONE:  south_east = TILE_FLOOR; break;
        case WALL_SOLID: south_east = 0xa; break;
        case WALL_DOOR:  south_east = 0x17; break;
        }
        break;
    case WALL_SOLID:
        switch (CombatWallNorth) {
        case WALL_NONE:  south_east = 0xd; break;
        case WALL_SOLID: south_east = 6; break;
        case WALL_DOOR:  south_east = 0x15; break;
        }
        break;
    }
    SetCombatMapTile(1, 0, north_west);
    SetCombatMapTile(2, 0, north_east);
    SetCombatMapTile(1, 1, south_west);
    SetCombatMapTile(2, 1, south_east);
}

/*
 * CombatBlockNorthEast   [$14d4e]
 * The north-east corner of the block (2 x 2 tiles), from the north and
 * east walls and the walls of the neighbours: the east wall of the north
 * one, the north wall of the east one (open diagonal when neither is
 * there).  As in CombatBlockNorthWest, a wall code other than 0, 1 or 3
 * leaves a tile unset: the original passes what its caller left in D2
 * and D5, and the byte of its frame it never wrote (sic).
 */
void CombatBlockNorthEast(uint8_t *x, uint8_t *y)
{
    uint8_t north_east = (uint8_t)__builtin_getreg(REG_D2);
    uint8_t north_west = (uint8_t)__builtin_getreg(REG_D5);
    uint8_t south_east = 0;
    int8_t north_neighbour_east, east_neighbour_north;
    struct NorthEastFrame f;

    north_neighbour_east = CombatWallBetween((int8_t)*x, (int8_t)*y - 1, DIR_EAST);
    east_neighbour_north = CombatWallBetween((int8_t)*x + 1, (int8_t)*y, DIR_NORTH);
    f.open = north_neighbour_east == WALL_NONE && east_neighbour_north == WALL_NONE;

    switch (CombatWallNorth) {
    case WALL_NONE:  north_west = north_neighbour_east == WALL_SOLID ? 4 : TILE_FLOOR; break;
    case WALL_SOLID: north_west = 5; break;
    case WALL_DOOR:  north_west = 0xf; break;
    }
    if (CombatWallNorth == WALL_NONE) {
        switch (north_neighbour_east) {
        case WALL_NONE:
            north_east = TILE_FLOOR;
            break;
        case WALL_SOLID:
            if (CombatWallEast == WALL_NONE)
                north_east = east_neighbour_north != WALL_NONE ? 0xb : 7;
            else
                north_east = 3;
            break;
        case WALL_DOOR:
            if (CombatWallEast == WALL_NONE)
                north_east = east_neighbour_north != WALL_NONE ? 0x18 : 7;
            else
                north_east = 1;
            break;
        }
    } else if (CombatWallEast != WALL_NONE) {
        north_east = 9;
    } else if (east_neighbour_north != WALL_NONE) {
        north_east = 5;
    } else {
        north_east = f.open ? 0x11 : 0x13;
    }
    switch (CombatWallNorth) {
    case WALL_NONE:  f.south_west = TILE_FLOOR; break;
    case WALL_SOLID: f.south_west = 0xa; break;
    case WALL_DOOR:  f.south_west = 0x10; break;
    }
    if (CombatWallNorth == WALL_NONE) {
        if (north_neighbour_east == WALL_NONE)
            south_east = TILE_FLOOR;
        else if (CombatWallEast != WALL_NONE)
            south_east = 4;
        else
            south_east = east_neighbour_north != WALL_NONE ? 0xc : 8;
    } else if (CombatWallEast != WALL_NONE) {
        south_east = 0xe;
    } else {
        south_east = east_neighbour_north != WALL_NONE ? 0xa : 0x17;
    }
    SetCombatMapTile(5, 0, north_west);
    SetCombatMapTile(6, 0, north_east);
    SetCombatMapTile(5, 1, f.south_west);
    SetCombatMapTile(6, 1, south_east);
}

/*
 * BuildCombatMap   [$14f30]
 * The dungeon combat map: all floor, then one block for each square
 * within 6 columns and 2 rows of the party.  The square's position is
 * passed by address to the corner blocks.
 */
void BuildCombatMap(void)
{
    int8_t x, y;

    SetMem(&Combatants.map->cell[0][0], sizeof(Combatants.map->cell), TILE_FLOOR);
    for (CombatMapOffsetY = -2; CombatMapOffsetY <= 2; CombatMapOffsetY++) {
        for (CombatMapOffsetX = -6; CombatMapOffsetX <= 6; CombatMapOffsetX++) {
            x = PartyX + CombatMapOffsetX;
            y = PartyY + CombatMapOffsetY;
            CombatWallWest = CombatWallBetween(x, y, DIR_WEST);
            CombatWallNorth = CombatWallBetween(x, y, DIR_NORTH);
            CombatWallEast = CombatWallBetween(x, y, DIR_EAST);
            CombatWallSouth = CombatWallBetween(x, y, DIR_SOUTH);
            CombatBlockFloorAndWest();
            CombatBlockNorthMiddle();
            CombatBlockNorthWest((uint8_t *)&x, (uint8_t *)&y);
            CombatBlockNorthEast((uint8_t *)&x, (uint8_t *)&y);
        }
    }
}

/*
 * WildernessTerrainFlags   [$1502c]
 * The flags of the terrain kind of the map (TF_ constants).  The original
 * copies the whole table on the stack first; a kind beyond the table
 * reads what lies above it there (the caller's frame pointer, then the
 * return address), as here.
 */
int8_t WildernessTerrainFlags(void)
{
    struct {
        struct TerrainFlagTable table;
        uint32_t frame_pointer;     /* where the original's frame keeps A5 */
    } copy;

    copy.table = TerrainFlagTable;
    copy.frame_pointer = __builtin_getreg(REG_A5);
    return (int8_t)copy.table.flags[CombatTerrainKind];
}

/*
 * PlaceWildStripCrossing   [$15058]
 * A crossing of the river at column x of row y (at most 4 squares, up to
 * the map's edge); the chance of the next one starts again from 1
 * (*crossing_chance = 1).
 */
void PlaceWildStripCrossing(int16_t x_word, int16_t y_word, uint8_t *crossing_chance)
{
    int8_t x = (int8_t)x_word, y = (int8_t)y_word;

    MAP_AT(x, y) = TILE_CROSSING;
    if (x < MAP_WIDTH - 1) {
        MAP_AT(x + 1, y) = TILE_CROSSING + RollDice(1, 2);
        if (x + 1 < MAP_WIDTH - 1)
            MAP_AT(x + 2, y) = TILE_CROSSING + RollDice(1, 2);
        if (x + 2 < MAP_WIDTH - 1)
            MAP_AT(x + 3, y) = TILE_CROSSING_END;
    }
    *crossing_chance = 1;
}

/*
 * PlaceWildStrip   [$15128]
 * When the area has a river: it runs from top to bottom, one column to the
 * right on every row, starting from a random column, always 6 squares
 * wide (bank, water, bank).  On each row a crossing replaces the water
 * with a chance of crossing_chance in 20, which counts the rows since the
 * last crossing (it starts at 1 and goes back to 1 after a crossing).
 */
void PlaceWildStrip(void)
{
    int8_t x, y;
    struct {
        uint8_t crossing_chance; /* its address goes to PlaceWildStripCrossing */
        uint8_t spare;          /* (the test writes a word there) */
    } strip;

    if (!GameVars->combat_river)
        return;
    x = 0x22 - RollDice(5, 4);
    while ((x + 2) % 7 > 0)
        x--;
    strip.crossing_chance = 1;
    for (y = 0; y < MAP_HEIGHT; y++) {
        if (x > MAP_WIDTH - 1)
            continue;
        MAP_AT(x, y) = TILE_STRIP_EDGE;
        if (x < MAP_WIDTH - 1) {
            if (RollDice(1, 20) <= (int16_t)strip.crossing_chance) {
                PlaceWildStripCrossing(x + 1, y, &strip.crossing_chance);
            } else {
                strip.crossing_chance++;
                MAP_AT(x + 1, y) = TILE_STRIP_EDGE + RollDice(1, 2);
                if (x + 1 < MAP_WIDTH - 1)
                    MAP_AT(x + 2, y) = TILE_STRIP_MID;
                if (x + 2 < MAP_WIDTH - 1)
                    MAP_AT(x + 3, y) = TILE_STRIP_MID;
                if (x + 3 < MAP_WIDTH - 1)
                    MAP_AT(x + 4, y) = TILE_STRIP_MID + RollDice(1, 2);
            }
        }
        if (x + 4 < MAP_WIDTH - 1)
            MAP_AT(x + 5, y) = TILE_STRIP_EDGE;
        x++;
    }
}

/*
 * PlaceWildTallObjects   [$152ce]
 * Trees and rocks on the squares of open ground with open ground above
 * them (not on barren terrain): the chance in 100 per square depends on
 * the terrain flags (a negative one becomes 1); a second roll within the
 * same chance gives a one-square object, otherwise it is two squares
 * tall.
 */
void PlaceWildTallObjects(void)
{
    int8_t chance;
    int8_t x, y;

    if (WildernessTerrainFlags() & TF_BARREN)
        return;
    chance = 5;
    if (WildernessTerrainFlags() & TerrainThinningFlags)
        chance -= 3;
    if (WildernessTerrainFlags() & TF_ROUGH)
        chance -= 3;
    if (WildernessTerrainFlags() & TF_ROCKS)
        chance += 2;
    if (WildernessTerrainFlags() & TF_WOODED)
        chance += 5;
    if (chance < 0)
        chance = 1;
    for (x = 0; x < MAP_WIDTH; x++) {
        for (y = 1; y < MAP_HEIGHT; y++) {
            if (TILE_KIND(MAP_AT(x, y)) != TILE_OPEN || TILE_KIND(MAP_AT(x, y - 1)) != TILE_OPEN)
                continue;
            if (RollDice(1, 100) > chance)
                continue;
            if (RollDice(1, 100) <= chance) {
                MAP_AT(x, y) = 0x29 + RollDice(1, 2);
            } else {
                MAP_AT(x, y - 1) = 0x1f + RollDice(1, 5);   /* top */
                MAP_AT(x, y) = 0x24 + RollDice(1, 5);       /* bottom */
            }
        }
    }
}

/*
 * DecorateWildGround   [$15468]
 * Scatters ground tiles on the open squares; the mix depends on a score
 * computed from the terrain flags.
 */
void DecorateWildGround(void)
{
    int16_t score;
    int8_t x, y;

    score = 50;
    if (WildernessTerrainFlags() & TF_BUSHES)
        score += 10;
    if (WildernessTerrainFlags() & TF_HILLS)
        score += 30;
    if (WildernessTerrainFlags() & TF_ROCKS)
        score += 20;
    if (WildernessTerrainFlags() & TF_ROUGH)
        score -= 10;
    if (WildernessTerrainFlags() & TerrainThinningFlags)
        score -= 20;
    if (WildernessTerrainFlags() & TF_BARREN)
        score -= 50;
    for (x = 0; x < MAP_WIDTH; x++) {
        for (y = 0; y < MAP_HEIGHT; y++) {
            if (TILE_KIND(MAP_AT(x, y)) != TILE_OPEN)
                continue;
            if (score >= -30 && score <= 9)
                PlaceWildGroundTile(x, y, 0, 0, 0, 30, 15);
            if (score >= 10 && score <= 29)
                PlaceWildGroundTile(x, y, 0, 1, 5, 20, 10);
            if (score >= 30 && score <= 69)
                PlaceWildGroundTile(x, y, 0, 2, 5, 10, 5);
            if (score >= 70 && score <= 89)
                PlaceWildGroundTile(x, y, 10, 2, 10, 10, 1);
            if (score >= 90 && score <= 110)
                PlaceWildGroundTile(x, y, 15, 5, 15, 10, 1);
        }
    }
}

/*
 * PlaceWildGroundTile   [$15624]
 * One roll of 1..100 picks the tile of square (x, y) from five kinds with
 * the given chances (the rest stays).  The second kind is tested twice
 * with the same limit in the original (one more than its chance), so the
 * variants $2D-$31 are never chosen.
 */
void PlaceWildGroundTile(int16_t x_word, int16_t y_word, int16_t chance1, int16_t chance2,
                         int16_t chance3, int16_t chance4, int16_t chance5)
{
    int8_t x = (int8_t)x_word, y = (int8_t)y_word;
    uint8_t c1 = (uint8_t)chance1, c2 = (uint8_t)chance2, c3 = (uint8_t)chance3;
    uint8_t c4 = (uint8_t)chance4, c5 = (uint8_t)chance5;
    uint8_t roll;

    roll = (uint8_t)RollDice(1, 100);
    if (roll <= c1)
        MAP_AT(x, y) = 0x31 + RollDice(1, 2);
#ifdef POD_FIX_BUGS
    /* fix: cumulative limits for the second and third kinds, as for the others */
    else if ((int16_t)roll <= c1 + c2)
        MAP_AT(x, y) = 0x2c;
    else if ((int16_t)roll <= c1 + c2 + c3)
        MAP_AT(x, y) = 0x2c + RollDice(1, 5);
#else
    else if ((int16_t)roll <= c1 + c2 + 1)
        MAP_AT(x, y) = 0x2c;
    else if ((int16_t)roll <= c1 + c2 + 1)             /* sic: never true */
        MAP_AT(x, y) = 0x2c + RollDice(1, 5);
#endif
    else if ((int16_t)roll <= c1 + c2 + c3 + c4)
        MAP_AT(x, y) = 0x44;
    else if ((int16_t)roll <= c1 + c2 + c3 + c4 + c5)
        MAP_AT(x, y) = 0x3d + RollDice(1, 6);
}

/*
 * GenerateWildernessMap   [$15792]
 * Grass everywhere, then the river, the tall objects and the ground.
 */
void GenerateWildernessMap(void)
{
    SetMem(&Combatants.map->cell[0][0], sizeof(Combatants.map->cell), TILE_GRASS);
    CombatTerrainKind = GameVars->wilderness_terrain;
    PlaceWildStrip();
    PlaceWildTallObjects();
    DecorateWildGround();
}

/*
 * LoadCombatBackdrop   [$157c4]
 * Loads the tileset of the combat (dungeon: the wall set of the area;
 * wilderness: by the style of the area) and makes the map.  The original
 * passes a fourth word ($19 / $27) that LoadCombatTileset does not read.
 */
void LoadCombatBackdrop(void)
{
    uint8_t style;

    if (GameVars->dungeon_area) {
        LoadCombatTileset(DungeonTileset, CurrentWallSet, 0);
    } else {
        if (GameVars->area_style == 1 || GameVars->area_style == 2)
            style = GameVars->area_style;
        else
            style = 0;
        LoadCombatTileset(WildernessTileset, style, 0);
    }
    Combatants.map->cursor_mark = 0;
    Combatants.map->cursor_shape = 1;
    Combatants.map->sight_through = 0;
    if (GameVars->dungeon_area)
        BuildCombatMap();
    else
        GenerateWildernessMap();
}

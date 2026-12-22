/* draw_3d_view.h - module m4af88 ($4AF88-$4BCDE): the 3D view of an area
 * (walls drawn from the wall definitions), walls and flags of the map
 * squares, the backdrop picture.  Hand-written interface of
 * src/draw_3d_view.c. */
#ifndef POD_DRAW_3D_VIEW_H
#define POD_DRAW_3D_VIEW_H

#define AREA_SIZE           16
#define AREA_LAST           15      /* last row/column of an area */
#define WALL_SYMBOLS        0x9c    /* symbols of one wall type */
#define WALLS_PER_SET       5       /* wall types of a wall set ($30C bytes) */

/* GameVars->area_style */
#define AREA_STYLE_OUTDOOR  0
#define AREA_STYLE_OUTDOOR2 4       /* also drawn with the sky; uses frame 0 */

/* the map of an area (GeoPlanes, loaded from a GEO file): four planes of
 * 16 x 16 squares, [y][x] */
struct AreaMap {
    uint8_t walls_ne[AREA_SIZE][AREA_SIZE];   /* wall type north (high nibble), east (low);
                                                 0: no wall */
    uint8_t walls_sw[AREA_SIZE][AREA_SIZE];   /* wall type south (high nibble), west (low) */
    uint8_t flags[AREA_SIZE][AREA_SIZE];      /* flags of the square (SquareFlags) */
    uint8_t passage[AREA_SIZE][AREA_SIZE];    /* 2 bits per side (N, E, S, W from bit 0): the
                                                 wall on that side can be crossed (0: blocked;
                                                 not read where there is no wall) */
};

/* one wall type of the wall definitions (WallDefs): the symbol drawn in
 * every cell of every view slot (0: nothing) */
struct WallDef {
    uint8_t symbol[WALL_SYMBOLS];
};

void DrawMapSymbol(int16_t x, int16_t y, int16_t wall, int16_t slot);
int8_t InsideArea(int16_t x, int16_t y);
int8_t CanMove(int16_t x, int16_t y, int16_t dir);
int8_t WallType(int16_t x, int16_t y, int16_t dir);
int8_t SquareFlags(int16_t x, int16_t y);
void Draw3DView(int16_t x, int16_t y, int16_t facing);
void LoadBackdrop(int16_t wall_set);

#endif

/* draw_3d_view.c - module m4af88 ($4AF88-$4BCDE) of the original program.
 *
 * The view of an area.  The area map (GeoPlanes) has 16 x 16 squares in
 * four planes of 256 bytes: plane 0 holds the walls north (high nibble)
 * and east (low nibble) of each square, plane 1 south and west, plane 2
 * the flags of the square, plane 3 two bits per side telling whether the
 * wall can be crossed.  Squares are addressed [y * 16 + x].
 * The 3D view is drawn from the farthest row of squares (depth 2) to the
 * nearest, each wall as a symbol of the wall definitions at one of ten
 * view slots; the overhead map replaces it when AreaViewMode is set.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"



/* directions (0 north, 2 east, 4 south, 6 west) */
#define DIR_NORTH           0
#define DIR_EAST            2
#define DIR_SOUTH           4
#define DIR_WEST            6

/* EclArea: areas with no wrap around their edges */
#define ECL_AREA_NONE       0
#define ECL_AREA_P          'P'

#define VIEW_GRID           11          /* cells of the view, each way */
#define VIEW_SLOTS          10

#define PICTURE_GROUP_VIEW  0x32
#define MAP_ICON_SET        0xca

extern struct WallDef *WallDefs;        /* $77D78 */
extern struct AreaMap *GeoPlanes;       /* $77D7C */
extern int8_t DirDX[];                    /* $71C2C */
extern int8_t DirDY[];                    /* $71C35 */
extern uint8_t EclArea;                   /* $77A0A */
extern int8_t AreaViewMode;               /* $77432 overhead map instead of the 3D view */
extern uint8_t SkyColour;                 /* $7792C */
extern uint8_t *BackdropPicture;          /* $779EC */
extern uint8_t BackdropChanged;           /* $779F7 */

extern uint8_t SlotFirstSymbol[VIEW_SLOTS];  /* $73814 first symbol of the slot in a wall definition */
extern uint8_t SlotWidth[VIEW_SLOTS];   /* $7381E cells of the slot */
extern uint8_t SlotHeight[VIEW_SLOTS];  /* $73828 */
extern int16_t SlotX[VIEW_SLOTS];       /* $73832 view cell of the slot */
extern int16_t SlotY[VIEW_SLOTS];       /* $73846 */
extern uint8_t ViewRedrawFlag;          /* $76950 cleared before every 3D view */
extern uint8_t BackdropShown;           /* $779F6 */
extern int32_t MapIconSetLoaded;        /* $77A68 */

extern __far char StrBackdrop[];        /* $4BCD8 name of the backdrop pictures */

/*
 * DrawMapSymbol   [$4af88]
 * Draws the symbols of wall type 'wall' (1..) for view slot 'slot' from
 * view cell x, y; cells outside the 11 x 11 view are skipped.
 */
void DrawMapSymbol(int16_t x, int16_t y, int16_t wall, int16_t slot)
{
    uint8_t symbol = SlotFirstSymbol[(uint8_t)slot];
    int16_t last_col = (int8_t)x + SlotWidth[(uint8_t)slot] - 1;
    int16_t last_row = (int8_t)y + SlotHeight[(uint8_t)slot] - 1;
    int16_t row, col;
    struct WallDef *def;

    for (row = (int8_t)y; row <= last_row; row++) {
        for (col = (int8_t)x; col <= last_col; col++) {
            def = &WallDefs[(uint8_t)wall - 1];
            if (row >= 0 && row < VIEW_GRID && col >= 0 && col < VIEW_GRID && def->symbol[symbol] != 0)
                DrawMapIcon(col + 2, row + 2, def->symbol[symbol], 1, 1);
            symbol++;
        }
    }
}

/*
 * InsideArea   [$4b064]
 */
int8_t InsideArea(int16_t x, int16_t y)
{
    int8_t sx = (int8_t)x, sy = (int8_t)y;

    return (int8_t)(sx <= AREA_SIZE - 1 && sx >= 0 && sy <= AREA_SIZE - 1 && sy >= 0);
}

/* outside the area: false where the edges do not wrap around */
#define NO_WRAP()   (EclArea == ECL_AREA_NONE || EclArea == ECL_AREA_P)

/* a coordinate past an edge comes back from the other side */
static int8_t wrap(int8_t c)
{
    if (c > AREA_SIZE - 1)
        return 0;
    if (c < 0)
        return AREA_SIZE - 1;
    return c;
}

/*
 * CanMove   [$4b094]
 * Whether the party can leave square x, y in direction 'dir': true
 * without a wall, otherwise the passage bits of that side (0: blocked).
 */
int8_t CanMove(int16_t x, int16_t y, int16_t dir)
{
    int8_t sx = (int8_t)x, sy = (int8_t)y;
    uint8_t passage;

    if (!InsideArea(sx, sy) && NO_WRAP())
        return 0;
    sx = wrap(sx);
    sy = wrap(sy);
    passage = 1;
    if (WallType(sx, sy, (uint8_t)dir)) {
        switch ((uint8_t)dir) {
        case DIR_NORTH:
            passage = GeoPlanes->passage[sy][sx] & 3;
            break;
        case DIR_EAST:
            passage = (GeoPlanes->passage[sy][sx] & 0x0c) >> 2;
            break;
        case DIR_SOUTH:
            passage = (GeoPlanes->passage[sy][sx] & 0x30) >> 4;
            break;
        case DIR_WEST:
            passage = (GeoPlanes->passage[sy][sx] & 0xc0) >> 6;
            break;
        }
    }
    return (int8_t)passage;
}

/* SAS/C built-in: the value of a register (4: D4) */
extern long __builtin_getreg(int reg);
#define REG_D4  4

/*
 * WallType   [$4b1de]
 * Wall type (0: none) on side 'dir' of square x, y.  For an odd
 * direction the original returns whatever its caller left in D4 (its
 * uninitialised result register): the result starts from D4 here too.
 */
int8_t WallType(int16_t x, int16_t y, int16_t dir)
{
    uint8_t wall = (uint8_t)__builtin_getreg(REG_D4);
    int8_t sx = (int8_t)x, sy = (int8_t)y;

    if (!InsideArea(sx, sy) && NO_WRAP())
        return 0;
    sx = wrap(sx);
    sy = wrap(sy);
    switch ((uint8_t)dir) {
    case DIR_NORTH:
        wall = (GeoPlanes->walls_ne[sy][sx] & 0xf0) >> 4;
        break;
    case DIR_EAST:
        wall = GeoPlanes->walls_ne[sy][sx] & 0x0f;
        break;
    case DIR_SOUTH:
        wall = (GeoPlanes->walls_sw[sy][sx] & 0xf0) >> 4;
        break;
    case DIR_WEST:
        wall = GeoPlanes->walls_sw[sy][sx] & 0x0f;
        break;
    }
    return (int8_t)wall;
}

/*
 * SquareFlags   [$4b2f8]
 */
int8_t SquareFlags(int16_t x, int16_t y)
{
    int8_t sx = (int8_t)x, sy = (int8_t)y;

    if (!InsideArea(sx, sy) && NO_WRAP())
        return 0;
    sx = wrap(sx);
    sy = wrap(sy);
    return (int8_t)GeoPlanes->flags[sy][sx];
}

/*
 * Draw3DView   [$4b374]
 * The view of the party at x, y facing 'facing': the walls of the
 * squares ahead, depth 2 (farthest) to 0; or the overhead map.
 */
void Draw3DView(int16_t x, int16_t y, int16_t facing)
{
    uint8_t ahead = (uint8_t)facing;
    uint8_t left, back, right;
    int16_t row_x, row_y;                  /* square of the row being drawn, in line with the party */
    int16_t sx, sy, offset;
    uint8_t i, wall, pending;
    int8_t depth;

    SwitchDisplayMode(0);
    SetCurrentPicture(NULL);
    if (AreaViewMode) {
        if (MapIconSetLoaded == 0)
            LoadMapIconSet(MAP_ICON_SET, 3);
        DrawOverheadMap((int8_t)x, (int8_t)y, ahead);
        return;
    }

    DrawOnFrontScreen(1);
    SetClipRect(0x1f4c, 0x1f4c, 0x1f78, 0x1f78);
    ViewRedrawFlag = 0;
    DrawSkyGround();
    left = (ahead + 6) % 8;
    back = (ahead + 4) % 8;
    right = (ahead + 2) % 8;
    row_x = (int8_t)x;
    row_y = (int8_t)y;
    depth = 2;
    row_x += (uint8_t)depth * DirDX[ahead];
    row_y += (uint8_t)depth * DirDY[ahead];
    do {
        switch ((uint8_t)depth) {
        case 2:
            /* far row: the walls facing the party (slot 0), joined by
             * slot 9 where two of them meet, from the centre leftwards ... */
            offset = 0;
            pending = 0;
            sx = row_x;
            sy = row_y;
            for (i = 0; i < 4; i++) {
                wall = WallType(sx, sy, ahead);
                if (!InsideArea(sx, sy) && !WallType(sx, sy, right))
                    pending = 0;
                if (wall == 0) {
                    if (pending && WallType(sx - DirDX[left], sy - DirDY[left], left))
                        DrawMapSymbol(offset + SlotX[9] + 1, SlotY[9], pending, 9);
                    pending = 0;
                } else {
                    if (pending)
                        DrawMapSymbol(offset + SlotX[9] + 1, SlotY[9], pending, 9);
                    pending = wall;
                    if (i < 3)
                        DrawMapSymbol(offset + SlotX[0], SlotY[0], wall, 0);
                }
                offset -= 2;
                sx += DirDX[left];
                sy += DirDY[left];
            }
            /* ... and rightwards */
            offset = 0;
            pending = 0;
            sx = row_x;
            sy = row_y;
            for (i = 0; i < 4; i++) {
                wall = WallType(sx, sy, ahead);
                if (!InsideArea(sx, sy) && !WallType(sx, sy, left))
                    pending = 0;
                if (wall == 0) {
                    if (pending && WallType(sx - DirDX[right], sy - DirDY[right], right))
                        DrawMapSymbol(offset + SlotX[9] - 1, SlotY[9], pending, 9);
                    pending = 0;
                } else {
                    if (pending)
                        DrawMapSymbol(offset + SlotX[9] - 1, SlotY[9], pending, 9);
                    pending = wall;
                    if (i != 0 && i < 3)
                        DrawMapSymbol(offset + SlotX[0], SlotY[0], wall, 0);
                }
                offset += 2;
                sx += DirDX[right];
                sy += DirDY[right];
            }
            /* side walls of the far row: left (slot 1), right (slot 2) */
            offset = 0;
            sx = row_x;
            sy = row_y;
            for (i = 0; i < 3; i++) {
                wall = WallType(sx, sy, left);
                if (wall) {
                    if (i == 0)
                        DrawMapSymbol(offset + SlotX[1], SlotY[1], wall, 1);
                    else
                        DrawMapSymbol(offset + SlotX[1] - 1, SlotY[1], wall, 1);
                }
                offset -= 2;
                sx += DirDX[left];
                sy += DirDY[left];
            }
            offset = 0;
            sx = row_x;
            sy = row_y;
            for (i = 0; i < 3; i++) {
                wall = WallType(sx, sy, right);
                if (wall) {
                    if (i == 0)
                        DrawMapSymbol(offset + SlotX[2], SlotY[2], wall, 2);
                    else
                        DrawMapSymbol(offset + SlotX[2] + 1, SlotY[2], wall, 2);
                }
                offset += 2;
                sx += DirDX[right];
                sy += DirDY[right];
            }
            break;

        case 1:
            /* middle row: front walls (slot 3), side walls (slots 4, 5),
             * from two squares on the left ... */
            sx = DirDX[left] + row_x + DirDX[left];
            sy = DirDY[left] + row_y + DirDY[left];
            offset = -6;
            for (i = 0; i < 3; i++) {
                wall = WallType(sx, sy, ahead);
                if (wall)
                    DrawMapSymbol(offset + SlotX[3], SlotY[3], wall, 3);
                wall = WallType(sx, sy, left);
                if (i != 0 && wall)
                    DrawMapSymbol(offset + SlotX[4], SlotY[4], wall, 4);
                offset += 3;
                sx += DirDX[right];
                sy += DirDY[right];
            }
            /* ... and from two squares on the right */
            sx = DirDX[right] + row_x + DirDX[right];
            sy = DirDY[right] + row_y + DirDY[right];
            offset = 6;
            for (i = 0; i < 3; i++) {
                wall = WallType(sx, sy, ahead);
                if (i < 2 && wall)
                    DrawMapSymbol(offset + SlotX[3], SlotY[3], wall, 3);
                wall = WallType(sx, sy, right);
                if (i != 0 && wall)
                    DrawMapSymbol(offset + SlotX[5], SlotY[5], wall, 5);
                offset -= 3;
                sx += DirDX[left];
                sy += DirDY[left];
            }
            break;

        case 0:
            /* near row: front walls (slot 6), side walls (slots 7, 8) */
            sx = row_x + DirDX[left];
            sy = row_y + DirDY[left];
            offset = -7;
            for (i = 0; i < 2; i++) {
                wall = WallType(sx, sy, ahead);
                if (wall)
                    DrawMapSymbol(offset + SlotX[6], SlotY[6], wall, 6);
                wall = WallType(sx, sy, left);
                if (i != 0 && wall)
                    DrawMapSymbol(offset + SlotX[7], SlotY[7], wall, 7);
                offset += 7;
                sx += DirDX[right];
                sy += DirDY[right];
            }
            sx = row_x + DirDX[right];
            sy = row_y + DirDY[right];
            offset = 7;
            for (i = 0; i < 2; i++) {
                wall = WallType(sx, sy, ahead);
                if (i < 1 && wall)
                    DrawMapSymbol(offset + SlotX[6], SlotY[6], wall, 6);
                wall = WallType(sx, sy, right);
                if (i != 0 && wall)
                    DrawMapSymbol(offset + SlotX[8], SlotY[8], wall, 8);
                offset -= 7;
                sx += DirDX[left];
                sy += DirDY[left];
            }
            break;
        }
        row_x += DirDX[back];
        row_y += DirDY[back];
        depth--;
    } while (depth != -1);

    ResetClipRect();
    UpdateScreen();
    if (BackdropChanged) {
        /* the original passes the backdrop or the sky picture data to
         * these two empty hooks */
        if (BackdropShown) {
            ViewHookNop2();
            ViewHookNop1();
        } else {
            ViewHookNop2();
            ViewHookNop1();
        }
        BackdropChanged = 0;
    }
}

/*
 * LoadBackdrop   [$4bc96]
 * Loads the backdrop picture of the wall set.
 */
void LoadBackdrop(int16_t wall_set)
{
    SetPictureGroup(PICTURE_GROUP_VIEW);
    LoadPicture((uint8_t *)StrBackdrop, (uint8_t)wall_set, 0, SkyColour, (uint8_t *)&BackdropPicture);
    BackdropHookNop();          /* the original passes $90, $20 and the picture data */
    BackdropChanged = 1;
}

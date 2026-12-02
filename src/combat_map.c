/* combat_map.c - module m4890a ($4890A-$4A35A) of the original program.
 *
 * The combat battlefield: a map of 50 x 25 cells (terrain codes) of which
 * a window of 7 x 7 cells is shown.  Every combatant occupies one or more
 * cells (its shape, from its size) from its map position; the occupancy
 * map tells which combatant stands on each cell.  Bodies of fallen party
 * members and the clouds of spells lie over the terrain.  Here: drawing
 * cells and combatants, scrolling the view, placing combatants and the
 * fall of a combatant, directions between combatants.
 * The module also holds a few small helpers of the game (keyboard, item
 * pool, quitting) and the first temple cures (blindness, disease).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * Output bytes passed to other functions are kept in small structures in
 * the order of the original stack frame: the test emulates the callee
 * writing words there, and the neighbouring bytes then change alike.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

/* ------------------------------------------------------------------ */
/* the battlefield                                                     */

#define VIEW_SIZE         7     /* cells of the visible window, each way */
#define MAX_COMBATANTS   60

/* terrain codes of the map cells (index of CombatTerrain) */
#define TERRAIN_DEFAULT  0x15   /* drawn for codes out of the table */
#define TERRAIN_PROBE    0x17   /* first value of ProbeCombatStep's terrain */
#define CELL_CLOUD_A     0x1b   /* cloud of a spell over the terrain */
#define CELL_CLOUD_B     0x1c
#define CELL_CLOUD_C     0x1d
#define CELL_STONE_BODY  0x1e   /* petrified body */
#define CELL_BODY        0x1f   /* dead body */
#define CELL_SPECIAL_20  0x20   /* reported by ProbeCombatStep like the clouds */
#define TERRAIN_LAST     0x46
#define MOVE_BLOCKED     0xff   /* CombatTerrain.move_cost: impassable */

/* direction index 8: no step (DirDX/DirDY are 0) */
#define DIR_NONE          8

/* screen coordinates of the view (cell units of 12 pixels from $1F44) */
#define VIEW_ORIGIN      0x1f44
#define VIEW_END         0x1f98
#define CELL_PIXELS      12

/* frame of the combat icons drawn over the aim cursor */
#define ICON_AIM_MARK    0x1e
/* frame of the combat icons for a falling combatant */
#define ICON_FALLING     0x18

#define SOUND_FALL        6
#define STATUS_GONE       8   /* Player.status: left the combat for good */

extern union CombatantSlot Combatants[]; /* $75E2A [1..CombatantCount]; [0] points to the map */
extern uint8_t CombatantCount;            /* $768FD */
extern struct CombatPos CombatantPos[]; /* $7629C */
extern uint8_t CombatOccupancy[MAP_HEIGHT][MAP_WIDTH];  /* $7641A combatant index per cell */
extern struct Body Bodies[];            /* $768F6 */
extern uint8_t BodyCount;                 /* $768FE */
extern struct Cloud *CloudList;         /* $75B8E */
extern int8_t DirDX[];                    /* $71C2C step of each direction 0..7 (8: none) */
extern int8_t DirDY[];                    /* $71C35 */
extern uint8_t *CombatTilesetPic;         /* $75CF4 terrain tiles */
extern uint8_t *CombatIconPic;            /* $77942 combat icons */
extern int8_t CombatantViewY[];           /* $77981 view row of each combatant */
extern uint8_t GameMode;                  /* $75B12 */
extern int8_t DemoMode;                   /* $75E23 the demo is running */
extern uint8_t DemoAbortedFlag;           /* $7502A */
extern uint16_t ItemPool;                  /* $76AE0 pool of the Item records */
extern uint8_t DiseaseEffects[];          /* $71DA2 [1..4] effects cured as disease */

extern struct CombatTerrain CombatTileInfo[];  /* $71C3A by terrain code */
extern struct Shape ShapeOffsets[];     /* $71D56 cells of each shape */
extern uint8_t CloudPartDir[];         /* $71DC7 [1..9]: direction of a cloud cell from its centre */
extern uint8_t TurnIsVisible;           /* $75E25 combat moves are shown on the screen */
extern uint8_t *TempleYesNoText;        /* $73446 question of the temple refusals */
extern uint8_t *TempleNotBlindText;     /* $73452 the character is not blind */
extern int8_t CombatantViewX[];         /* $77945 view column of each combatant (index 0 unused) */

#define MAP             (Combatants[0].map)
#define MAP_CELL(x, y)  (MAP->cell[(int8_t)(y)][(int8_t)(x)])

extern __far char MsgNotDiseased2[];     /* $4A35A */
extern __far char MsgIsCured3[];         /* $4A36A */

/* output bytes of ShapeCell (dy first, as in the original frame) */
struct ShapeOut {
    int8_t dy;
    int8_t dx;
};

/* output bytes of CombatMapCell */
struct CellOut {
    uint8_t terrain;
    uint8_t who;
};

/*
 * InitHookNop   [$4890a]
 * Empty hook called while the game starts.
 */
void InitHookNop(void)
{
}

/*
 * SetDemoAborted   [$4890c]
 */
void SetDemoAborted(int16_t aborted)
{
    DemoAbortedFlag = (uint8_t)aborted;
}

/*
 * IsDemoAborted   [$48914]
 */
int8_t IsDemoAborted(void)
{
    return (int8_t)DemoAbortedFlag;
}

/*
 * ClearMem   [$4891c]
 */
void ClearMem(int32_t address, int16_t size)
{
    SetMem((uint8_t *)address, size, 0);
}

/*
 * QuitGame   [$4892e]
 * Frees the resources, stops the music, closes the system and leaves.
 */
void QuitGame(void)
{
    FreeResource(0);
    UnloadMusicModule();
    ShutdownSystem();
    RunExitHandlers(0);
}

/*
 * ReadGameKey   [$48946]
 * Reads a key (in the demo only when one is waiting: Esc or ` stop the
 * demo).  Ctrl-S and Ctrl-T switch sound and music; the keys typed ahead
 * are swallowed, handling these two.  Codes from $100 lose $80.
 */
int8_t ReadGameKey(void)
{
    int16_t key;

    if (DemoMode) {
        if (KeyPressed())
            key = GetKey();
        else
            key = 0;
        if (key == KEY_ESC || key == '`')
            SetDemoAborted(1);
    } else {
        key = GetKey();
    }
    if (key == 0x13)
        ToggleSound();
    if (key == 0x14)
        ToggleMusic();
    if (key != 0) {
        while (KeyPressed()) {
            key = GetKey();
            if (key == 0x13)
                ToggleSound();
            if (key == 0x14)
                ToggleMusic();
        }
    }
    if (key >= 0x100)
        key -= 0x80;
    return (int8_t)key;
}

/*
 * FlushKeys   [$489ce]
 */
void FlushKeys(void)
{
    FlushKeyboard();
}

/*
 * FlushKeyboard   [$489d2]
 */
void FlushKeyboard(void)
{
    if (KeyPressed())
        ReadGameKey();
    FlushInput();
}

/*
 * NewItem   [$489e4]
 * A new Item record from the item pool.
 */
int32_t NewItem(void)
{
    Item *item;

    PoolAlloc((uint8_t *)&item, sizeof(Item), (uint8_t *)&ItemPool);
    return (int32_t)item;
}

/*
 * FreeItem   [$48a04]
 * Gives the item *item_ptr (an Item **) back to the pool.
 */
void FreeItem(uint8_t *item_ptr)
{
    PoolFree((int32_t)*(Item **)item_ptr, sizeof(Item), (uint8_t *)&ItemPool);
}

/*
 * ResetCombatants   [$48a24]
 * Clears the positions of the combatants 1..60.
 */
void ResetCombatants(void)
{
    ClearMem((int32_t)&CombatantPos[1], MAX_COMBATANTS * sizeof(struct CombatPos));
    CombatantCount = 0;
}

/*
 * ShapeCell   [$48a38]
 * Offset of cell 'part' (0..5) of a shape from its position; false when
 * the shape has no such cell (or the shape is 0).
 */
int8_t ShapeCell(int16_t shape, int16_t part, uint8_t *dx, uint8_t *dy)
{
    struct ShapeCellOffset *offset;

    if ((uint8_t)shape == 0)
        return 0;
    offset = &ShapeOffsets[(uint8_t)shape].part[(uint8_t)part];
    *dx = offset->dx;
    *dy = offset->dy;
    return (int8_t)((int8_t)*dx >= 0);
}

/*
 * UpdateViewPositions   [$48a98]
 * Recomputes the view cell of every combatant after a scroll.
 */
void UpdateViewPositions(void)
{
    uint8_t i;

    for (i = 1; i <= CombatantCount; i++) {
        CombatantViewX[i] = (int8_t)(CombatantPos[i].x - MAP->view_x);
        CombatantViewY[i] = (int8_t)(CombatantPos[i].y - MAP->view_y);
    }
}

/*
 * SelectCombatTileset   [$48b02]
 */
void SelectCombatTileset(void)
{
    SetCurrentPicture(CombatTilesetPic);
}

/*
 * RedrawGroundAt   [$48b0e]
 * Redraws the cells of the cursor at map cell x, y (with the aim mark if
 * wanted), then the combatant standing on that cell.
 */
void RedrawGroundAt(int16_t x, int16_t y)
{
    int8_t map_x = (int8_t)x, map_y = (int8_t)y;
    int8_t view_x, view_y;
    uint8_t part;
    struct CellOut cell;
    struct ShapeOut off;
    Player *pl;

    view_x = (int8_t)(map_x - MAP->view_x);
    view_y = (int8_t)(map_y - MAP->view_y);
    ClipCombatView();
    for (part = 0; part < SHAPE_PARTS; part++) {
        if (!ShapeCell(MAP->cursor_shape, part, (uint8_t *)&off.dx, (uint8_t *)&off.dy))
            continue;
        if (!InView(off.dx + view_x, off.dy + view_y))
            continue;
        DrawCombatCell(off.dx + view_x, off.dy + view_y, off.dx + map_x, off.dy + map_y);
        if (MAP->cursor_mark)
            DrawCombatIcon(off.dx + view_x, off.dy + view_y, 0, 0, ICON_AIM_MARK);
    }
    CombatMapCell(map_x, map_y, &cell.who, &cell.terrain);
    if (cell.who != 0 && CombatantVisible(Combatants[cell.who].pl, 0)) {
        pl = Combatants[cell.who].pl;
        DrawCombatIcon(CombatantViewX[cell.who], CombatantViewY[cell.who],
                       pl->turn->facing, 0, pl->icon_slot);
    }
    ResetClipRect();
}

/*
 * RedrawCombatCell   [$48cbc]
 * Redraws map cell x, y and the combatant standing on it.
 */
void RedrawCombatCell(int16_t x, int16_t y)
{
    int8_t map_x = (int8_t)x, map_y = (int8_t)y;
    int8_t view_x, view_y;
    struct CellOut cell;
    Player *pl;

    view_x = (int8_t)(map_x - MAP->view_x);
    view_y = (int8_t)(map_y - MAP->view_y);
    ClipCombatView();
    DrawCombatCellAt(view_x, view_y, 0);
    CombatMapCell(map_x, map_y, &cell.who, &cell.terrain);
    if (cell.who != 0 && CombatantVisible(Combatants[cell.who].pl, 0)) {
        pl = Combatants[cell.who].pl;
        DrawCombatIcon(CombatantViewX[cell.who], CombatantViewY[cell.who],
                       pl->turn->facing, 0, pl->icon_slot);
    }
    ResetClipRect();
}

/*
 * RebuildOccupancy   [$48daa]
 * Marks on the occupancy map the cells of every combatant on the map and
 * recomputes their view positions.
 */
void RebuildOccupancy(void)
{
    uint8_t *occupancy = &CombatOccupancy[0][0];
    uint8_t i, part;
    struct ShapeOut off;

    ClearMem((int32_t)CombatOccupancy, MAP_HEIGHT * MAP_WIDTH);
    for (i = 1; i <= CombatantCount; i++) {
        if (CombatantPos[i].shape == 0)
            continue;
        for (part = 0; part < SHAPE_PARTS; part++) {
            if (ShapeCell(CombatantPos[i].shape, part, (uint8_t *)&off.dx, (uint8_t *)&off.dy))
                occupancy[(int32_t)(int16_t)(CombatantPos[i].y + off.dy) * MAP_WIDTH
                          + (int16_t)(CombatantPos[i].x + off.dx)] = i;
        }
        CombatantViewX[i] = (int8_t)(CombatantPos[i].x - MAP->view_x);
        CombatantViewY[i] = (int8_t)(CombatantPos[i].y - MAP->view_y);
    }
}

/*
 * CombatMapCell   [$48eda]
 * The combatant standing on map cell x, y and its terrain (both 0 off the
 * map).
 */
void CombatMapCell(int16_t x, int16_t y, uint8_t *who, uint8_t *terrain)
{
    int8_t map_x = (int8_t)x, map_y = (int8_t)y;

    if (map_x < 0 || map_x >= MAP_WIDTH || map_y < 0 || map_y >= MAP_HEIGHT) {
        *who = 0;
        *terrain = 0;
    } else {
        *terrain = MAP_CELL(map_x, map_y);
        *who = CombatOccupancy[map_y][map_x];
    }
}

/* outputs of CombatMapCell in DrawCombatCellAt: both bytes at odd
 * addresses, as in the original (the low byte of the parameter 'who'
 * and a byte local) */
struct CellAtOut {
    uint8_t pad_0;
    uint8_t who;
    uint8_t pad_2;
    uint8_t terrain;
};

/*
 * DrawCombatCellAt   [$48f3e]
 * Draws view cell view_x, view_y; when a combatant stands there (or when
 * 'who' names one) all the cells of that combatant are drawn instead.
 */
void DrawCombatCellAt(int16_t view_x, int16_t view_y, int16_t who)
{
    int8_t vx = (int8_t)view_x, vy = (int8_t)view_y;
    int8_t map_x, map_y;
    uint8_t shape, part;
    struct CellAtOut cell;
    struct ShapeOut off;

    cell.who = (uint8_t)who;
    if (cell.who == 0) {
        map_x = (int8_t)(vx + MAP->view_x);
        map_y = (int8_t)(vy + MAP->view_y);
        CombatMapCell(map_x, map_y, &cell.who, &cell.terrain);
    }
    if (cell.who != 0) {
        vx = CombatantViewX[cell.who];
        vy = CombatantViewY[cell.who];
        map_x = (int8_t)(vx + MAP->view_x);
        map_y = (int8_t)(vy + MAP->view_y);
        shape = CombatantPos[cell.who].shape;
        for (part = 0; part < SHAPE_PARTS; part++) {
            if (ShapeCell(shape, part, (uint8_t *)&off.dx, (uint8_t *)&off.dy) &&
                InView(off.dx + vx, off.dy + vy))
                DrawCombatCell(off.dx + vx, off.dy + vy, off.dx + map_x, off.dy + map_y);
        }
    } else if (InView(vx, vy)) {
        DrawCombatCell(vx, vy, map_x, map_y);
    }
}

/*
 * InView   [$490b4]
 * The view cell lies inside the 7 x 7 window.
 */
int8_t InView(int16_t view_x, int16_t view_y)
{
    int8_t vx = (int8_t)view_x, vy = (int8_t)view_y;

    return (int8_t)(vx >= 0 && vx < VIEW_SIZE && vy >= 0 && vy < VIEW_SIZE);
}

/*
 * CombatantVisible   [$490e4]
 * The combatant is on the map and inside the view: with 'whole' set every
 * cell of it must be visible, otherwise one is enough.
 */
int8_t CombatantVisible(Player *pl, int16_t whole)
{
    uint8_t index, part;
    int8_t visible = 1;
    struct ShapeOut off;

    index = (uint8_t)CombatantIndex(pl);
    if (CombatantPos[index].shape == 0)
        return 0;
    for (part = 0; part < SHAPE_PARTS; part++) {
        if (!ShapeCell(CombatantPos[index].shape, part, (uint8_t *)&off.dx, (uint8_t *)&off.dy))
            continue;
        if (InView(off.dx + CombatantViewX[index], off.dy + CombatantViewY[index])) {
            visible = 1;
            if (!(int8_t)whole)
                return 1;
        } else {
            visible = 0;
            if ((int8_t)whole)
                return 0;
        }
    }
    return visible;
}

/*
 * ScrollViewTo   [$491c0]
 * Scrolls the view so that map cell x, y lies within 'margin' cells of
 * its centre ($FF: always scroll), redrawing it; false when no scroll is
 * needed.
 */
int8_t ScrollViewTo(int16_t x, int16_t y, int16_t margin)
{
    int8_t tx = (int8_t)x, ty = (int8_t)y;
    int8_t centre_x, centre_y;
    int8_t left, right, top, bottom;
    int8_t col, row, map_x, map_y;
    uint8_t m;

    centre_x = (int8_t)(MAP->view_x + 3);
    centre_y = (int8_t)(MAP->view_y + 3);
    m = (uint8_t)margin;
    if ((uint8_t)margin == 0xff)
        m = 0;
    left = (int8_t)(centre_x - m);
    right = (int8_t)(centre_x + m);
    top = (int8_t)(centre_y - m);
    bottom = (int8_t)(centre_y + m);
    if ((uint8_t)margin != 0xff && tx >= left && tx <= right && ty >= top && ty <= bottom)
        return 0;

    /* move the centre towards the cell, keeping the view on the map */
    if (tx < left) {
        while (tx < centre_x && centre_x > 3)
            centre_x--;
    } else if (tx > right) {
        while (tx > centre_x && centre_x < MAP_WIDTH - 4)
            centre_x++;
    }
    if (ty < top) {
        while (ty < centre_y && centre_y > 3)
            centre_y--;
    } else if (ty > bottom) {
        while (ty > centre_y && centre_y < MAP_HEIGHT - 4)
            centre_y++;
    }
    MAP->view_x = centre_x - 3;
    MAP->view_y = centre_y - 3;

    map_y = (int8_t)MAP->view_y;
    for (row = 0; row < VIEW_SIZE; row++) {
        map_x = (int8_t)MAP->view_x;
        for (col = 0; col < VIEW_SIZE; col++) {
            DrawCombatCell(col, row, map_x, map_y);
            map_x++;
        }
        map_y++;
    }
    UpdateViewPositions();
    return 1;
}

/*
 * CenterView   [$49334]
 * Brings map cell x, y (moved one step in direction 'dir', 8: none)
 * within 'margin' cells of the centre of the view, redrawing the
 * combatants when it scrolls, then redraws cell x, y and the cursor there.
 */
void CenterView(int16_t x, int16_t y, int16_t margin, int16_t dir)
{
    int8_t target_x, target_y;
    uint8_t i;
    Player *pl;

    DrawOnFrontScreen(1);
    target_x = (int8_t)x + DirDX[(uint8_t)dir];
    target_y = (int8_t)y + DirDY[(uint8_t)dir];
    if (ScrollViewTo(target_x, target_y, (uint8_t)margin)) {
        ClipCombatView();
        for (i = 1; i <= CombatantCount; i++) {
            pl = Combatants[i].pl;
            if (pl != NULL && pl->active && CombatantPos[i].shape != 0 &&
                CombatantVisible(pl, 0))
                DrawCombatIcon(CombatantViewX[i], CombatantViewY[i], pl->turn->facing, 0,
                               pl->icon_slot);
        }
        ResetClipRect();
    }
    RedrawCombatCell((int8_t)x, (int8_t)y);
    if (!InView(target_x - MAP->view_x, target_y - MAP->view_y)) {
        if (target_x > MAP_WIDTH - 1)
            target_x = MAP_WIDTH - 1;
        if (target_x < 0)
            target_x = 0;
        if (target_y > MAP_HEIGHT - 1)
            target_y = MAP_HEIGHT - 1;
        if (target_y < 0)
            target_y = 0;
    }
    RedrawGroundAt(target_x, target_y);
    UpdateScreen();
}

/*
 * CenterOnCombatant   [$49488]
 * Shows the combatant facing 'facing' with icon frame 'frame': brings it
 * into view, erases it when it turns to the other side (facing / 4
 * changes), when it changes frame or when 'erase' is set, and draws it
 * again unless 'erase' is set.
 */
void CenterOnCombatant(Player *pl, int16_t facing, int16_t frame, int16_t erase)
{
    uint8_t index;
    int8_t x, y;

    index = (uint8_t)CombatantIndex(pl);
    if (!CombatantVisible(pl, 1) && TurnIsVisible) {
        y = CombatantY(pl);
        x = CombatantX(pl);
        CenterView(x, y, 3, DIR_NONE);
    }
    if ((pl->turn->facing / 4 != (uint8_t)facing / 4 || (int8_t)frame || (int8_t)erase) &&
        TurnIsVisible)
        DrawCombatCellAt(0, 0, index);
    pl->turn->facing = (uint8_t)facing;
    if (!(int8_t)erase && CombatantVisible(pl, 0) && TurnIsVisible) {
        ClipCombatView();
        DrawCombatIcon(CombatantViewX[index], CombatantViewY[index], (uint8_t)facing,
                       (int8_t)frame, pl->icon_slot);
        ResetClipRect();
        UpdateScreen();
    }
}

/*
 * CombatantX   [$4958c]
 */
int8_t CombatantX(Player *pl)
{
    return (int8_t)CombatantPos[(uint8_t)CombatantIndex(pl)].x;
}

/*
 * CombatantY   [$495b8]
 */
int8_t CombatantY(Player *pl)
{
    return (int8_t)CombatantPos[(uint8_t)CombatantIndex(pl)].y;
}

/*
 * CombatantSize   [$495e4]
 */
int8_t CombatantSize(Player *pl)
{
    return (int8_t)CombatantPos[(uint8_t)CombatantIndex(pl)].shape;
}

/*
 * CombatantIndex   [$49610]
 * Index of the combatant in Combatants (1..CombatantCount), 0 if absent.
 */
int16_t CombatantIndex(Player *pl)
{
    int8_t found = 0;
    uint8_t i = 0;

    do {
        i++;
        if (Combatants[i].pl == pl)
            found = 1;
    } while (!found && i != CombatantCount);
    return found ? i : 0;
}

/* locals of ProbeCombatStep in the order of the original frame */
struct ProbeLocals {
    uint8_t pad;
    int8_t  dy;
    int8_t  dx;
    int8_t  y;
    uint8_t terrain;
    uint8_t who;
};

/*
 * ProbeCombatStep   [$4964e]
 * What the combatant would meet stepping in direction 'dir' (8: where it
 * stands): another combatant on one of its cells (*occupant), the terrain
 * costing most to enter (*terrain; 0 when a cell is off the map) and a
 * cloud or other special cell (*special).
 */
void ProbeCombatStep(Player *pl, int16_t dir, uint8_t *occupant, uint8_t *terrain, uint8_t *special)
{
    struct ProbeLocals l;
    uint8_t index, part, worst_cost;
    int8_t x, cell_x, cell_y;

    *occupant = 0;
    *terrain = TERRAIN_PROBE;
    worst_cost = 1;
    *special = 0;
    index = (uint8_t)CombatantIndex(pl);
    x = (int8_t)CombatantPos[index].x;
    l.y = (int8_t)CombatantPos[index].y;
    for (part = 0; part < SHAPE_PARTS; part++) {
        if (!ShapeCell(CombatantPos[index].shape, part, (uint8_t *)&l.dx, (uint8_t *)&l.dy))
            continue;
        cell_x = (int8_t)(x + l.dx + DirDX[(uint8_t)dir]);
        cell_y = (int8_t)(l.y + l.dy + DirDY[(uint8_t)dir]);
        CombatMapCell(cell_x, cell_y, &l.who, &l.terrain);
        if (l.who == index)
            l.who = 0;
        if (l.who != 0)
            *occupant = l.who;
        if (l.terrain == CELL_CLOUD_A || l.terrain == CELL_CLOUD_B ||
            l.terrain == CELL_CLOUD_C || l.terrain == CELL_SPECIAL_20)
            *special = l.terrain;
        if (l.terrain == 0 || *terrain == 0) {
            *terrain = 0;
        } else if (CombatTileInfo[l.terrain].move_cost >= worst_cost) {
            worst_cost = CombatTileInfo[l.terrain].move_cost;
            *terrain = l.terrain;
        }
    }
}

/*
 * CombatantFalls   [$497c4]
 * A combatant falls: the animation, and for a party member a body left on
 * the map (unless it already has one); the combatant leaves the map.
 * Outside combat only the sound.
 */
void CombatantFalls(Player *pl)
{
    uint8_t i, index, step, part;
    int8_t x, y;
    struct ShapeOut off;
    uint8_t under;

    if (GameMode != GM_COMBAT) {
        PlaySound(SOUND_FALL);
        WaitShort();
        return;
    }
    for (i = 1; i < 9 && Bodies[i].pl != pl; i++)
        ;
    if (i < 9)
        return;

    index = (uint8_t)CombatantIndex(pl);
    x = CombatantX(pl);
    y = CombatantY(pl);
    if (!CombatantVisible(pl, 1))
        CenterView(x, y, 3, DIR_NONE);
    DrawCombatCellAt(0, 0, index);
    PlaySound(SOUND_FALL);
    ClipCombatView();
    for (step = 0; step < 9; step++) {
        for (part = 0; part < SHAPE_PARTS; part++) {
            if (ShapeCell(CombatantPos[index].shape, part, (uint8_t *)&off.dx, (uint8_t *)&off.dy) &&
                InView(off.dx + CombatantViewX[index], off.dy + CombatantViewY[index]))
                DrawCombatIcon(off.dx + CombatantViewX[index], off.dy + CombatantViewY[index],
                               3, step & 1, ICON_FALLING);
        }
        UpdateScreen();
        WaitMillis(10);
    }
    ResetClipRect();

    if (!pl->turn->not_party && pl->status != STATUS_GONE) {
        under = CombatCellWithOverlays(x, y);
        BodyCount++;
        Bodies[BodyCount].cell = under;
        if (MAP_CELL(x, y) != CELL_CLOUD_C && MAP_CELL(x, y) != CELL_CLOUD_B) {
            if (pl->status == STATUS_PETRIFIED)
                MAP_CELL(x, y) = CELL_STONE_BODY;
            else
                MAP_CELL(x, y) = CELL_BODY;
        }
        Bodies[BodyCount].pl = pl;
        Bodies[BodyCount].x = x;
        Bodies[BodyCount].y = y;
    }
    WaitShort();
    DrawCombatCellAt(0, 0, index);
    CombatantPos[(uint8_t)CombatantIndex(pl)].shape = 0;
    RebuildOccupancy();
    CenterView(MAP->view_x + 3, MAP->view_y + 3, 3, DIR_NONE);
    pl->turn->initiative = 0;
    pl->turn->movement_left = 0;
    pl->turn->guarding = 0;
}

/* locals of PlaceCombatant in the order of the original frame */
struct PlaceLocals {
    uint8_t pad;
    uint8_t special;
    uint8_t terrain;
    uint8_t who;
};

/*
 * PlaceCombatant   [$49ace]
 * Puts the combatant on map cell x, y if the cells are free and passable
 * (true; outside combat always true).  With 'revive' a party member's
 * body is taken away and the terrain under it restored, unless another
 * body lies on that cell.
 */
int8_t PlaceCombatant(Player *pl, int16_t x, int16_t y, int16_t revive)
{
    struct PlaceLocals l;
    uint8_t index, i;
    int8_t placed, body_left;

    if (GameMode != GM_COMBAT)
        return 1;
    placed = 0;
    index = (uint8_t)CombatantIndex(pl);
    CombatantPos[index].shape = pl->combat_size & 0x7f;
    CombatantPos[index].x = (uint8_t)x;
    CombatantPos[index].y = (uint8_t)y;
    ProbeCombatStep(pl, DIR_NONE, &l.who, &l.terrain, &l.special);
    if (l.who != 0 || l.terrain == 0 || CombatTileInfo[l.terrain].move_cost == MOVE_BLOCKED) {
        CombatantPos[index].shape = 0;
        return placed;
    }
    placed = 1;
    if ((int8_t)revive && !pl->turn->not_party) {
        for (i = 1; i <= BodyCount; i++) {
            if (Bodies[i].pl == pl) {
                if (Bodies[i].cell != CELL_BODY)
                    l.terrain = Bodies[i].cell;
                SetMem((uint8_t *)&Bodies[i], sizeof(struct Body), 0);
            }
        }
        body_left = 0;
        for (i = 1; i <= BodyCount; i++) {
            if (Bodies[i].pl != NULL && Bodies[i].x == (uint8_t)x && Bodies[i].y == (uint8_t)y)
                body_left = 1;
        }
        if (!body_left)
            MAP->cell[(uint8_t)y][(uint8_t)x] = l.terrain;
    }
    RebuildOccupancy();
    return placed;
}

/*
 * SetCombatantFrame   [$49ca4]
 * Shows the combatant with the cursor of its shape on it (with the aim
 * mark if 'mark' is set), bringing it within 'margin' cells of the view
 * centre; then the cursor is a single cell again.
 */
void SetCombatantFrame(Player *pl, int16_t margin, int16_t mark)
{
    int8_t x, y;

    MAP->cursor_mark = (uint8_t)mark;
    MAP->cursor_shape = CombatantPos[(uint8_t)CombatantIndex(pl)].shape;
    if (TurnIsVisible) {
        y = CombatantY(pl);
        x = CombatantX(pl);
        CenterView(x, y, (uint8_t)margin, DIR_NONE);
    }
    MAP->cursor_mark = 0;
    MAP->cursor_shape = 1;
}

/*
 * ClipCombatView   [$49d22]
 */
void ClipCombatView(void)
{
    SetClipRect(VIEW_ORIGIN, VIEW_ORIGIN, VIEW_END, VIEW_END);
}

/*
 * CombatCellWithOverlays   [$49d3a]
 * The terrain under a cloud cell or a body on map cell x, y (the cell
 * code itself otherwise).
 */
int8_t CombatCellWithOverlays(int16_t x, int16_t y)
{
    int8_t map_x = (int8_t)x, map_y = (int8_t)y;
    uint8_t code;
    uint8_t i;
    struct Cloud *cloud;

    code = MAP_CELL(map_x, map_y);
    if (code == CELL_CLOUD_C || code == CELL_CLOUD_B || code == CELL_CLOUD_A) {
        for (cloud = CloudList; cloud != NULL; cloud = cloud->next) {
            for (i = 1; i <= 9; i++) {
                if (cloud->present[i] &&
                    DirDX[CloudPartDir[i]] + cloud->x == map_x &&
                    DirDY[CloudPartDir[i]] + cloud->y == map_y)
                    code = cloud->cell[i];
            }
        }
    } else if (code == CELL_BODY) {
        for (i = 1; i <= BodyCount; i++) {
            if (Bodies[i].x == map_x && Bodies[i].y == map_y)
                code = Bodies[i].cell;
        }
    }
    return (int8_t)code;
}

/* ratios of the sector borders: tan(67.5) and tan(22.5) in 1/256 */
#define STEEP(d)    ((int16_t)((d) * 0x26a) / 0x100)
#define SHALLOW(d)  ((int16_t)((d) * 0x6a) / 0x100)

/*
 * DirectionBetween   [$49e56]
 * Direction (0 north .. 7, clockwise) from x1, y1 towards x2, y2: the
 * first direction whose 45-degree sector holds the target.
 */
int8_t DirectionBetween(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    int16_t dx, dy;
    uint8_t dir = 0;
    int8_t found = 0;

    dx = AbsByte(x2 - x1);
    dy = AbsByte(y2 - y1);
    while (!found) {
        switch (dir) {
        case 0:     /* north */
            found = !(y1 < y2 || dy < STEEP(dx));
            break;
        case 1:     /* north-east */
            found = y2 < y1 && x1 < x2 && dy <= STEEP(dx) && SHALLOW(dx) <= dy;
            break;
        case 2:     /* east */
            found = !(x2 < x1 || SHALLOW(dx) < dy);
            break;
        case 3:     /* south-east */
            found = y1 < y2 && x1 < x2 && dy <= STEEP(dx) && SHALLOW(dx) <= dy;
            break;
        case 4:     /* south */
            found = !(y2 < y1 || dy < STEEP(dx));
            break;
        case 5:     /* south-west */
            found = y1 < y2 && x2 < x1 && dy <= STEEP(dx) && SHALLOW(dx) <= dy;
            break;
        case 6:     /* west */
            found = !(x1 < x2 || SHALLOW(dx) < dy);
            break;
        case 7:     /* north-west */
            found = y2 < y1 && x2 < x1 && dy <= STEEP(dx) && SHALLOW(dx) <= dy;
            break;
        }
        if (!found)
            dir++;
    }
    return (int8_t)dir;
}

/*
 * DirectionToward   [$4a02a]
 */
int8_t DirectionToward(Player *from, Player *to)
{
    int8_t to_x, to_y, from_x, from_y;

    to_y = CombatantY(to);
    to_x = CombatantX(to);
    from_y = CombatantY(from);
    from_x = CombatantX(from);
    return DirectionBetween(from_x, from_y, to_x, to_y);
}

/*
 * DrawCombatCell   [$4a078]
 * Draws view cell view_x, view_y with the terrain of map cell map_x,
 * map_y; a cloud or a body is drawn from the icons over the terrain
 * under it.
 */
void DrawCombatCell(int16_t view_x, int16_t view_y, int16_t map_x, int16_t map_y)
{
    int16_t sx, sy;
    uint8_t code, frame;
    uint8_t i;

    sx = (int8_t)view_x * CELL_PIXELS + VIEW_ORIGIN;
    sy = (int8_t)view_y * CELL_PIXELS + VIEW_ORIGIN;
    code = MAP_CELL(map_x, map_y);
    if (code > TERRAIN_LAST || code == 0)
        code = TERRAIN_DEFAULT;
    frame = CombatTileInfo[code].frame;
    if (code == CELL_CLOUD_C || code == CELL_CLOUD_B || code == CELL_CLOUD_A ||
        code == CELL_BODY || code == CELL_STONE_BODY) {
        code = CombatCellWithOverlays((int8_t)map_x, (int8_t)map_y);
        if (code == CELL_STONE_BODY || code == CELL_BODY) {
            for (i = 1; i <= BodyCount; i++) {
                if (Bodies[i].x == (int8_t)map_x && Bodies[i].y == (int8_t)map_y)
                    code = Bodies[i].cell;
            }
        }
        if (code > TERRAIN_LAST || code == 0)
            code = TERRAIN_DEFAULT;
        DrawFrameFrontAt(sx, sy, CombatTileInfo[code].frame + 1, 0, CombatTilesetPic);
        DrawFrameFrontAt(sx, sy, frame + 0xf, 1, CombatIconPic);
    } else {
        DrawFrameFrontAt(sx, sy, frame + 1, 0, CombatTilesetPic);
    }
}

/*
 * TempleRefuse   [$4a206]
 * Shows why the cure is not needed and asks whether to pay anyway.
 */
int8_t TempleRefuse(int32_t message)
{
    int8_t answer;

    PlayerMessage(CurrentPlayer, (uint8_t *)message, 0, 0);
    answer = AskYesNo(TempleYesNoText);
    ClearMessageArea();
    return answer;
}

/*
 * TempleCureBlindness   [$4a238]
 * The original prints a message buffer it never fills (sic).
 */
void TempleCureBlindness(void)
{
    char message[41];
    uint8_t found[4];
    int8_t go_on = 1;

    if (!FindEffect(CurrentPlayer, EF_BLIND, found))
        go_on = TempleRefuse((int32_t)TempleNotBlindText);
    if (go_on == 1)
        RemoveEffect(CurrentPlayer, EF_BLIND, NULL);
    PlayerMessage(CurrentPlayer, (uint8_t *)message, 10, 1);
}

/*
 * TempleCureDisease   [$4a29c]
 * Removes the four disease effects, if the character has one.
 */
void TempleCureDisease(void)
{
    char message[41];
    uint8_t found[4];
    int8_t diseased = 0;
    uint8_t i;

    for (i = 1; i <= 4; i++) {
        if (FindEffect(CurrentPlayer, DiseaseEffects[i], found)) {
            diseased = 1;
            break;
        }
    }
    if (diseased) {
        EffectAddSuppressed = 1;
        for (i = 1; i <= 4; i++)
            RemoveEffect(CurrentPlayer, DiseaseEffects[i], NULL);
        RecomputeStat(CurrentPlayer, AB_STR);
        EffectAddSuppressed = 0;
        strcpy(message, MsgIsCured3);
    } else {
        strcpy(message, MsgNotDiseased2);
    }
    PlayerMessage(CurrentPlayer, (uint8_t *)message, 0, 1);
}

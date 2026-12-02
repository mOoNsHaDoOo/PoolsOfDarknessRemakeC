/* find_in_area.c - module m374d8 ($374D8-$38374) of the original program.
 *
 * Combat geometry: lines on the combat map (Bresenham steps), line of
 * sight over the terrain, the front arc of a facing, and the search of
 * the combatants a spell area or a missile can reach.  Then small helpers
 * of the user interface: the entries of the next menu, the button gadget
 * class, the status and menu lines, the Yes/No question and the "Press
 * Return" prompt.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * FmtButtonKey ($3815C) is listed among the functions of the module but
 * is the format string "%c" used by ButtonClassProc: it stays as data.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C builtin reading a register, as <dos.h> declares it (the header
 * itself brings in the AmigaOS includes) */
extern long __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D6  6
#define REG_D7  7

#define SHAPE_CELLS      6       /* cells of a combatant's shape (ShapeCell) */
#define NO_CELL          (-1)
#define FACING_ANY       0xff    /* InFrontArc: any direction */
#define FACING_ALL       8       /* InFrontArc: the whole circle */

extern struct CombatMap *Combatants;      /* $75E2A the combat map */
extern struct CombatPos CombatantPos[];  /* $7629C */
extern uint8_t CombatantCount;             /* $768FD */
extern uint8_t AreaCount;                  /* $76D44 */
extern struct AreaHit TargetX[];         /* $76C50 */
extern int8_t DirDX[9];                    /* $71C2C x step of each direction (8: none) */
extern int8_t DirDY[9];                    /* $71C35 */
extern uint8_t StepDirection[3][3];       /* $71C12 direction of a step: [sy + 1][sx + 1] */
extern struct TerrainType CombatTileInfo[];  /* $71C3A one per terrain type */
extern uint8_t GameMode;                   /* $75B12 */
extern int32_t (*PrevButtonClassProc)();    /* $74F30 handler replaced by ButtonClassProc */
extern uint8_t PartyListReclick;           /* $72362 */
extern uint8_t TreasurePartyPick;         /* $72361 the party list picked a member in the treasure menu */
extern Player *ChosenPlayer;              /* $74F8A member clicked in the party list */
extern uint8_t *YesNoMenu;                /* $734DE */
extern int8_t YesNoKeys;                  /* $772B6 passed to ChooseMenu by AskYesNo */

extern __far char FmtButtonKey[];        /* $3815C "%c" */
extern __far char MsgPressReturn[];      /* $38374 */
extern __far char LabelReturn[];         /* $3838E */

/* AddUiGadget reads a list of tags and values, ended by 0 */
typedef void (*GadgetListFn)(int16_t tag, ...);
#define AddGadgetList ((GadgetListFn)AddUiGadget)

/*
 * EmptyFunction   [$374d8]
 * Nothing calls it.
 */
void EmptyFunction(void)
{
}

/*
 * SignOf   [$374da]
 */
int16_t SignOf(int16_t n)
{
    if (n < 0)
        return -1;
    if (n > 0)
        return 1;
    return 0;
}

/*
 * SortAreaResults   [$374fc]
 * Sorts the combatants found by distance; at the same distance one in an
 * orthogonal direction comes before one in a diagonal direction of a
 * higher number.
 */
void SortAreaResults(void)
{
    uint8_t i, j;
    uint8_t facing_i, facing_j;
    struct AreaHit swap;

    if (AreaCount <= 1)
        return;
    for (i = 1; i <= AreaCount - 1; i++) {
        for (j = i + 1; j <= AreaCount; j++) {
            facing_i = TargetX[i].facing;
            facing_j = TargetX[j].facing;
            if (TargetX[j].distance < TargetX[i].distance ||
                (TargetX[j].distance == TargetX[i].distance && facing_j < facing_i &&
                 facing_j % 2 <= facing_i % 2)) {
                swap = TargetX[i];
                TargetX[i] = TargetX[j];
                TargetX[j] = swap;
            }
        }
    }
}

/*
 * LineInit   [$37608]
 * Prepares a line (struct Line) whose ends are set.
 */
void LineInit(uint8_t *line_ptr)
{
    struct Line *ln = (struct Line *)line_ptr;

    ln->x = ln->x0;
    ln->y = ln->y0;
    ln->dx = Abs(ln->x1 - ln->x0);
    ln->dy = Abs(ln->y1 - ln->y0);
    ln->step_x = SignOf(ln->x1 - ln->x0);
    ln->step_y = SignOf(ln->y1 - ln->y0);
    ln->error = 0;
    ln->length = 0;
}

/*
 * LineStep   [$3766e]
 * Moves to the next cell of the line; false when the end was reached
 * already.  Also sets the direction of the step.
 */
int8_t LineStep(uint8_t *line_ptr)
{
    struct Line *ln = (struct Line *)line_ptr;
    int8_t moved = 0;
    int8_t sx = 1, sy = 1;            /* step + 1: index into StepDirection */

    if (ln->dx >= ln->dy) {
        if (ln->x != ln->x1) {
            ln->x += ln->step_x;
            sx = ln->step_x + 1;
            ln->error += ln->dy;
            ln->error += ln->dy;
            ln->length++;
            ln->length++;
            if (ln->error >= ln->dx) {
                ln->error -= ln->dx;
                ln->error -= ln->dx;
                ln->y += ln->step_y;
                sy = ln->step_y + 1;
                ln->length++;
            }
            moved = 1;
        }
    } else if (ln->y != ln->y1) {
        ln->y += ln->step_y;
        sy = ln->step_y + 1;
        ln->error += ln->dx;
        ln->error += ln->dx;
        ln->length++;
        ln->length++;
        if (ln->error >= ln->dy) {
            ln->error -= ln->dy;
            ln->error -= ln->dy;
            ln->x += ln->step_x;
            sx = ln->step_x + 1;
            ln->length++;
        }
        moved = 1;
    }
    ln->direction = StepDirection[sy][sx];
    return moved;
}

/*
 * LineOfSight   [$37798]
 * Walks the line from (from_x, from_y) to (*to_x, *to_y) while the
 * sight passes over the terrain (the eyes start at the eye level of the
 * first cell and go to the same level at the end) and the line is not
 * longer than twice *distance + 1.  On success *distance (a word) gets
 * the length of the line; otherwise also *to_x, *to_y get the cell where
 * the sight stopped.
 */
int8_t LineOfSight(int16_t from_x, int16_t from_y, uint8_t *to_x, int32_t to_y, uint8_t *distance)
{
    struct Line sight;              /* height of the eyes along the way */
    struct Line path;
    int8_t x = (int8_t)from_x, y = (int8_t)from_y;
    uint16_t range;
    uint8_t eye;
    int8_t arrived;

    range = *(uint16_t *)distance * 2 + 1;
    path.x0 = x;
    path.y0 = y;
    path.x1 = (int8_t)*to_x;
    path.y1 = *(int8_t *)to_y;
    LineInit((uint8_t *)&path);

    sight.x0 = 0;
    sight.y0 = CombatTileInfo[Combatants->cell[y][x]].eye_level;
    sight.x1 = (path.dx > path.dy) ? path.dx : path.dy;
    sight.y1 = CombatTileInfo[Combatants->cell[y][x]].eye_level;
    LineInit((uint8_t *)&sight);

    arrived = 0;
    do {
        if ((!Combatants->sight_through &&
             (int16_t)CombatTileInfo[Combatants->cell[path.y][path.x]].obstacle > sight.y) ||
            (uint16_t)path.length > range) {
            *to_x = (uint8_t)path.x;
            *(uint8_t *)to_y = (uint8_t)path.y;
            *(uint16_t *)distance = path.length;
            return 0;
        }
        LineStep((uint8_t *)&sight);
        arrived = !LineStep((uint8_t *)&path);
    } while (!arrived);
    *(uint16_t *)distance = path.length;
    return 1;
}

/*
 * InFrontArc   [$378f4]
 * True when the cell (to_x, to_y) is in the arc in front of (from_x,
 * from_y) looking in direction `facing` (0..7; FACING_ANY counts as
 * FACING_ALL, the whole circle): the cell next to the origin in that
 * direction and the 90-degree cone from there.  Cells off the map give
 * false.  A facing above 8 leaves the result undefined: the original
 * returns what its caller had in register D6 (kept, sic).
 */
static int8_t in_front_arc(struct ArcArgs *arg, int8_t in_arc)
{
    int8_t x = (int8_t)arg->from_x, y = (int8_t)arg->from_y;
    int8_t tx = (int8_t)arg->to_x, ty = (int8_t)arg->to_y;
    uint8_t dir = (uint8_t)arg->facing;
    int8_t fx, fy;                    /* the cell in front */

    if (x < 0 || x > MAP_WIDTH - 1 || y < 0 || y > MAP_HEIGHT - 1 ||
        tx < 0 || tx > MAP_WIDTH - 1 || ty < 0 || ty > MAP_HEIGHT - 1)
        return 0;
    if (dir == FACING_ANY)
        dir = FACING_ALL;
    fx = x + DirDX[dir];
    fy = y + DirDY[dir];
    if ((x == tx && y == ty) || (fx == tx && fy == ty))
        return 1;

    switch (dir) {
    case 0:     /* north: above the two diagonals through the front cell */
        in_arc = (tx >= fx && fy + (fx - tx) >= ty) || (tx <= fx && fy + (tx - fx) >= ty);
        break;
    case 1:
        in_arc = (tx >= fx && fy + (fx - tx) >= ty) || (tx >= fy + fx - ty && ty <= fy);
        break;
    case 2:
        in_arc = (tx >= fy + fx - ty && ty <= fy) || (tx >= ty + fx - fy && ty >= fy);
        break;
    case 3:
        in_arc = (tx >= ty + fx - fy && ty >= fy) || (tx >= fx && ty >= fy + (tx - fx));
        break;
    case 4:
        in_arc = (tx >= fx && ty >= fy + (tx - fx)) || (tx <= fx && ty >= fy + (fx - tx));
        break;
    case 5:
        in_arc = (tx <= fx && ty >= fy + (fx - tx)) || (fy + fx - ty >= tx && ty >= fy);
        break;
    case 6:
        in_arc = (fy + fx - ty >= tx && ty >= fy) || (ty + fx - fy >= tx && ty <= fy);
        break;
    case 7:
        in_arc = (ty + fx - fy >= tx && ty <= fy) || (tx <= fx && fy + (tx - fx) >= ty);
        break;
    case 8:
        in_arc = 1;
        break;
    }
    return in_arc;
}

int8_t InFrontArc(int16_t from_x, int16_t from_y, int16_t to_x, int16_t to_y, int16_t facing)
{
    /* the caller's D6 must be read before anything uses the register:
     * the arguments are passed on by address, so that SAS/C does not
     * load them into registers first */
    return in_front_arc((struct ArcArgs *)&from_x, (int8_t)getreg(REG_D6));
}

/*
 * FindInArea   [$37bd4]
 * Lists in TargetX the combatants (AreaCount of them) one of whose cells
 * a cell of the shape `shape` at (x, y) sees, in the arc of `facing`,
 * within `range`; for each the shortest line and, when facing is not a
 * direction, the first direction whose arc holds it.  Then sorts them.
 * The best pair of cells is kept from combatant to combatant: one seen
 * only from 255 or more starts from the registers of the caller (sic).
 */
static void find_in_area(struct AreaArgs *arg, uint8_t best_from, uint8_t best_to)
{
    int16_t x = arg->x, y = arg->y, range = arg->range, facing = arg->facing, shape = arg->shape;
    int16_t distance;                  /* in/out of LineOfSight */
    int8_t target_y[SHAPE_CELLS];
    int8_t target_x[SHAPE_CELLS];
    int8_t origin_y[SHAPE_CELLS];
    int8_t origin_x[SHAPE_CELLS];
    /* the bytes the calls write, in the order of the original frame (the
     * callees may write a word at an even address) */
    struct {
        int8_t unused;
        int8_t cell_y, cell_x;        /* outputs of ShapeCell */
        int8_t seen_y, seen_x;        /* in/out of LineOfSight */
        int8_t found;                 /* the combatant is seen */
        int16_t even;                  /* puts the structure on an even address */
    } v;
    uint8_t from, to, n, dir;
    uint16_t best;

    for (n = 0; n < SHAPE_CELLS; n++) {
        if (ShapeCell((uint8_t)shape, n, (uint8_t *)&v.cell_x, (uint8_t *)&v.cell_y)) {
            origin_x[n] = (int8_t)x + v.cell_x;
            origin_y[n] = (int8_t)y + v.cell_y;
        } else {
            origin_x[n] = NO_CELL;
        }
    }

    AreaCount = 0;
    for (n = 1; n <= CombatantCount; n++) {
        if (CombatantPos[n].shape == 0)
            continue;
        v.found = 0;
        best = 0xff;
        for (to = 0; to < SHAPE_CELLS; to++) {
            if (ShapeCell(CombatantPos[n].shape, to, (uint8_t *)&v.cell_x, (uint8_t *)&v.cell_y)) {
                target_x[to] = CombatantPos[n].x + v.cell_x;
                target_y[to] = CombatantPos[n].y + v.cell_y;
            } else {
                target_x[to] = NO_CELL;
            }
        }
        for (to = 0; to < SHAPE_CELLS; to++) {
            if (target_x[to] < 0)
                continue;
            for (from = 0; from < SHAPE_CELLS; from++) {
                if (origin_x[from] < 0)
                    continue;
                if (!InFrontArc(origin_x[from], origin_y[from], target_x[to], target_y[to],
                                (uint8_t)facing))
                    continue;
                v.seen_x = target_x[to];
                v.seen_y = target_y[to];
                distance = range;
                if (LineOfSight(origin_x[from], origin_y[from], (uint8_t *)&v.seen_x,
                                (int32_t)&v.seen_y, (uint8_t *)&distance)) {
                    v.found = 1;
                    if ((uint16_t)distance < best) {
                        best = distance;
                        best_from = from;
                        best_to = to;
                    }
                }
            }
        }
        if (!v.found)
            continue;

        AreaCount++;
        TargetX[AreaCount].combatant = n;
        TargetX[AreaCount].distance = (uint8_t)best;
        dir = 0;
        if ((uint8_t)facing < FACING_ALL) {
            dir = (uint8_t)facing;
        } else {
            while (!InFrontArc(origin_x[best_from], origin_y[best_from],
                               target_x[best_to], target_y[best_to], dir))
                dir++;
        }
        TargetX[AreaCount].facing = dir;
    }
    SortAreaResults();
}

void FindInArea(int16_t x, int16_t y, int16_t range, int16_t facing, int16_t shape)
{
    /* the caller's D6 and D7 must be read before anything uses them (the
     * arguments are passed on by address, see InFrontArc) */
    find_in_area((struct AreaArgs *)&x, (uint8_t)getreg(REG_D6), (uint8_t)getreg(REG_D7));
}

/*
 * MenuAddEntry   [$37ed4]
 * Enables `entry` as the *count-th entry of the next menu (two bytes per
 * entry in MenuEntries); the first one clears the list.
 */
int32_t MenuAddEntry(int16_t entry, uint8_t *count)
{
    uint8_t n;

    if (*count == 0)
        SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
    n = *count;
    MenuEntries[(uint32_t)n * 2] = (uint8_t)entry;
    (*count)++;
    return (int32_t)n * 2;
}

/*
 * MenuInitEntries   [$37f0a]
 * Enables the entries 0 .. last of the next menu.
 */
void MenuInitEntries(int16_t last)
{
    uint8_t n;

    SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
    for (n = 0; n <= (uint8_t)last; n++)
        MenuEntries[(uint32_t)n * 2] = n;
}

/*
 * ButtonClassProc   [$37f40]
 * Handler of the button gadgets (the class installed by
 * InstallButtonClass), for the gadgets with flag $20; the others go to
 * the handler it replaced.  Message 1 draws the button (pressed with
 * flags 1 or 8; flag 2 hidden; flag 1 or $40 change the colour of the
 * label, flags 1 and $40 leave out the hot key, the first letter drawn
 * again in another colour); message 2 tells whether the pointer (mouse_x,
 * mouse_y) is on it.  The button is `height` cells of 4 units long.
 */
int32_t ButtonClassProc(uint8_t *gadget_ptr, int16_t message, int16_t mouse_x, int16_t mouse_y)
{
    Gadget *g = (Gadget *)gadget_ptr;
    int16_t bottom, right, top, left;
    int16_t style, colour;
    int16_t cell;

    if (!(g->flags & 0x20))
        return (*PrevButtonClassProc)(gadget_ptr, message, mouse_x, mouse_y);

    if (message == 1) {
        g->flags |= 0x80;
        if (g->flags & 0x02)
            return 0;
        style = (g->flags & 0x09) ? 3 : 0;
        DrawResourcePicture(g->x, g->y, 1, style + 0x0d);         /* left end */
        for (cell = 0; cell < g->height; cell++)
            DrawResourcePicture(g->x, g->y + cell * 4, 1, style + 0x0e);
        DrawResourcePicture(g->x, g->y + (cell - 1) * 4, 1, style + 0x0f);  /* right end */
        if (style)
            style = 1;                                           /* pressed */
        top = g->y;
        VirtualToPixel(g->x, top, (uint8_t *)&left, (uint8_t *)&top);
        if (g->flags & 0x01)
            colour = 0x6e;
        else if (g->flags & 0x40)
            colour = style ? 0x6a : 0x6f;
        else
            colour = style ? 0x68 : 0x6a;
        if (style && ScreenHeight() >= 300)
            style = 2;
        PrintAtColour(left + 1, top, colour, (int32_t)g->text);
        if (!(g->flags & 0x41))
            PrintAtColour(left + 1, top, (style ? 0x0a : 0x0f) + 0x60, (int32_t)FmtButtonKey,
                          (int16_t)*(char *)g->text);
        return 0;
    }

    if (message == 2) {
        if (g->flags & 0x03)
            return 0;
        VirtualToPixel(g->x - 1, g->y - 2, (uint8_t *)&left, (uint8_t *)&top);
        VirtualToPixel(g->x + 5, g->y + g->height * 4 + 2, (uint8_t *)&right, (uint8_t *)&bottom);
        return left <= mouse_x && mouse_x < right && top <= mouse_y && mouse_y < bottom;
    }

    return (*PrevButtonClassProc)(gadget_ptr, message, mouse_x, mouse_y);
}

/*
 * InstallButtonClass   [$38160]
 */
void InstallButtonClass(void)
{
    PrevButtonClassProc = (int32_t (*)())SetGadgetClass(1, (uint8_t *)ButtonClassProc);
}

/*
 * PartyListReclicked   [$38174]
 */
int8_t PartyListReclicked(void)
{
    return (int8_t)PartyListReclick;
}

/*
 * SetPartyListReclicked   [$3817c]
 */
void SetPartyListReclicked(int16_t reclicked)
{
    PartyListReclick = (uint8_t)reclicked;
}

/*
 * SetChosenPlayer   [$38184]
 */
void SetChosenPlayer(Player *pl)
{
    ChosenPlayer = pl;
}

/*
 * GetChosenPlayer   [$3818c]
 */
int32_t GetChosenPlayer(void)
{
    return (int32_t)ChosenPlayer;
}

/*
 * SetTreasurePartyPick   [$38192]
 */
void SetTreasurePartyPick(int16_t picked)
{
    TreasurePartyPick = (uint8_t)picked;
}

/*
 * TreasurePartyPicked   [$3819a]
 */
int8_t TreasurePartyPicked(void)
{
    return (int8_t)TreasurePartyPick;
}

/*
 * MenuEntryAt   [$381a2]
 * The index-th line of a menu list (TextLine), NULL beyond the end.
 */
int32_t MenuEntryAt(int16_t index, uint8_t *list)
{
    TextLine *line = (TextLine *)list;
    int16_t n;

    for (n = 0; line != NULL && n != index; n++)
        line = line->next;
    if (n != index)
        return 0;
    return (int32_t)line;
}

/*
 * MenuLength   [$381d0]
 */
int16_t MenuLength(uint8_t *list)
{
    TextLine *line;
    int16_t n = 0;

    for (line = (TextLine *)list; line != NULL; line = line->next)
        n++;
    return n;
}

/*
 * ClearStatusLine   [$381ee]
 * Redraws the frame picture under the status line (the combat frame in
 * combat).
 */
void ClearStatusLine(void)
{
    SetClipRect(0x1f9d, 0x1f40, 0x1fa4, 0x1fe0);
    if (GameMode == GM_COMBAT)
        DrawResourcePicture(0x1f40, 0x1f40, 1, 6);
    else
        DrawResourcePicture(0x1f40, 0x1f40, 1, 4);
    ResetClipRect();
    InvalidateMenuBar();
}

/*
 * ClearMenuLine   [$38244]
 */
void ClearMenuLine(void)
{
    SetClipRect(0x1f98, 0x1f40, 0x1f9d, 0x1fe0);
    DrawResourcePicture(0x1f40, 0x1f40, 1, 6);
    ResetClipRect();
}

/*
 * RedrawFrameResetMenu   [$38276]
 */
void RedrawFrameResetMenu(void)
{
    DrawResourcePicture(0x1f40, 0x1f40, 1, 6);
    InvalidateMenuBar();
}

/*
 * AskYesNo   [$38292]
 * Asks `question` with the Yes/No menu until one of them is chosen
 * (Return means yes, Esc and ` no).  True for yes.
 */
int8_t AskYesNo(uint8_t *question)
{
    uint8_t choice;

    MenuInitEntries(1);
    do {
        choice = ChooseMenu((int32_t)question, YesNoMenu, 1, YesNoKeys);
        if (SpecialChoiceFlag) {
            if (choice == '\r')
                choice = 0;
            else if (choice == 0x1b || choice == '`')
                choice = 1;
            else
                choice = 2;
        }
    } while (choice > 1);
    return (int8_t)(choice == 0);
}

/*
 * ShowPressReturn   [$38300]
 * The prompt to go on, with a "Return" button.
 */
void ShowPressReturn(void)
{
    FlushKeys();
    DrawOnFrontScreen(1);
    ClearStatusLine();
    PrintAt(7, 0x18, 10, 6, (int32_t)MsgPressReturn);
    InvalidateMenuBar();
    BeginGadgets();
    AddGadgetList(1, 0x1f9e, 0x1f78, (int32_t)LabelReturn, 0x24, 6, 0x20, 0x40,
                  0x14, 0x16, 0x15, 0);
    DrawGadgets(1);
    UpdateScreen();
}

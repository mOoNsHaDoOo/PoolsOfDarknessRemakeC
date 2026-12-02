/* place_combatants.c - module m1586c ($1586C-$1662C) of the original
 * program.
 *
 * Start of a combat: the combat turn records, the combat map, and the
 * placement of every combatant.  Each side is deployed in a group of
 * 11 x 6 squares (the party where it stands, the enemies in front of it
 * or around it), filling the group in growing rings from its middle; a
 * group that is full, or blocked by walls, moves to another side.  The
 * party members that cannot be placed but are not real members (summoned
 * creatures...) are removed; the dead and the petrified lie as bodies.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgBattleBegins[];    /* $16618 */


extern struct CombatantTable Combatants; /* $75E2A */
extern struct CombatantPos CombatantPos[]; /* $7629C */
extern struct Body Bodies[];            /* $768F6 */
extern uint8_t BodyCount;                 /* $768FE */
extern uint8_t CombatantCount;            /* $768FD */
extern uint8_t CombatOccupancy[COMBAT_MAP_W * COMBAT_MAP_H]; /* $7641A */
extern uint8_t DeployMasks[2][DEPLOY_MASKS][DEPLOY_H][DEPLOY_W];  /* $76092 [side] */
extern int8_t DeployGroupX[2];            /* $7640A group of each side, in dungeon squares */
extern int8_t DeployGroupY[2];            /* $7640C */
extern uint8_t PartyFacing;
extern uint8_t SavedPartyFacing;          /* $76412 */
extern uint8_t DeployFacing;              /* $76413 facing the masks were made for */
extern uint8_t DeployShape;               /* $76414 */
extern int8_t PartyX;                     /* $75F20 */
extern int8_t PartyY;                     /* $75F21 */
extern int8_t DirDX[8];                   /* $71C2C */
extern int8_t DirDY[8];                   /* $71C35 */
extern struct CombatTile CombatTileInfo[]; /* $71C3A */
extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t SideCounts;                /* party members fighting */
extern uint8_t EnemySideCount;            /* $75CF3 */
extern uint8_t CombatRound;
extern uint8_t CombatEndRound;
extern uint8_t MagicOn;
extern uint8_t BigPicId;
extern uint8_t HitRollValue;
extern uint32_t LastThrownItem;
extern uint16_t CombatTurnPool;
extern void *CloudList;                 /* $75B8E */

extern uint8_t DeployMoveDirs[][4];      /* $70CB1 [dir][k] directions the group may move to */
extern uint8_t DeployRingDirs[][4];      /* $70CC1 [dir][k] direction the rings grow towards */
extern uint8_t CombatFacingOfDir[4];      /* $70CD1 combat facing of each of the 4 directions */
extern int8_t DeployRingStartX[2][4];    /* $70CD5 [moved][dir] first square of a ring: column ... */
extern int8_t DeployRingStartY[2][4];    /* $70CDD ... and row */
extern struct DeployRowSpan DeployShapes[][DEPLOY_H]; /* $70CE5 [shape][row] */
extern int8_t PlacingSide;                /* $76090 side being placed */
extern int8_t DeployGroupDir[2];          /* $7640E direction (0..3) of the group of each side */
extern uint8_t DeployFirstRing[2];        /* $76410 squares in the first ring of each side */
extern int8_t DeployRow;                  /* $76415 row being set / of a body */
extern int8_t DeployCol;                  /* $76416 column being set / of a body */
extern uint8_t EnemyDeployDir;            /* $76417 direction the last enemy group came from */
extern uint8_t PlacingIndex;              /* $76418 combatant being placed (index of Combatants) */
extern uint8_t EnemyDirections;           /* $768FC directions (bits 0-3) the enemies come from */
extern uint8_t CombatJustEnded;           /* $75E24 a combat has just ended */
extern uint8_t ViewRedrawFlag, UnusedCombatFlag1, UnusedCombatFlag2, MenuHasKeys;


#define STATUS_GONE      8      /* not in the combat (no body) */
#define STATUS_FLED      9
#define TILE_BODY        0x1f
#define TILE_STATUE      0x1e
#define EVENT_COMBAT_TURN 8

/*
 * InitCombatants   [$1586c]
 * Gives every combatant a cleared turn record, his facing (the party's,
 * the other side turned around); the extra combatants beyond the party
 * members on the party's side get a control code above the party count.
 */
void InitCombatants(void)
{
    struct Player *pl;
    uint8_t n = 0;
    uint8_t ctrl;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        RecalcStats(pl);
        n++;
        PoolAlloc((uint8_t *)&pl->turn, sizeof(struct CombatTurn), (uint8_t *)&CombatTurnPool);
        SetMem((uint8_t *)pl->turn, sizeof(struct CombatTurn), 0);
        if (n > GameVars->party_count)
            pl->turn->not_party = 1;
        pl->turn->facing = CombatFacingOfDir[PartyFacing / 2];
        if (pl->combat_side == 1)
            pl->turn->facing = (pl->turn->facing + 4) % 8;
        ctrl = pl->control & 0x7f;
        if (pl->combat_side == 0 && pl->turn->not_party == 1 && (ctrl == 0 || ctrl > 0x66))
            pl->control = GameVars->party_count + 0x80;
        pl->turn->initialised = 1;
    }
}

/*
 * OutsideDeployGrid   [$15944]
 * Beyond the group both across and along (a corner outside it).
 */
int8_t OutsideDeployGrid(int16_t x_word, int16_t y_word)
{
    int8_t x = (int8_t)x_word, y = (int8_t)y_word;

    if (x >= 0 && x < DEPLOY_W)
        return 0;
    if (y < 0 || y >= DEPLOY_H)
        return 1;
    return 0;
}

/*
 * TryPlaceCombatant   [$15970]
 * Puts combatant index on square (x, y) of the group at (group_x,
 * group_y) if the mask allows it, then checks the map square: free, on
 * the map and passable keeps it (and takes the square out of the mask).
 */
int8_t TryPlaceCombatant(int16_t index_word, int16_t x_word, int16_t y_word, int16_t group_x, int16_t group_y,
                       int16_t mask_word)
{
    uint8_t index = (uint8_t)index_word, mask = (uint8_t)mask_word;
    int8_t x = (int8_t)x_word, y = (int8_t)y_word, gy = (int8_t)group_y;
    uint8_t occupant, tile, unused;   /* outputs of ProbeCombatStep */

    if (x < 0 || y < 0 || x > DEPLOY_W - 1 || y > DEPLOY_H - 1)
        return 0;
    if (!DeployMasks[PlacingSide][mask][y][x])
        return 0;
    /* the groups are staggered like the dungeon blocks (SetCombatMapTile) */
    CombatantPos[index].x = (int8_t)group_x * 6 + gy * 5 + x + 0x16;
    CombatantPos[index].y = gy * 5 + y + 10;
    ProbeCombatStep(COMBATANT(index), 8, &occupant, &tile, &unused);
    if (occupant == 0 && tile > 0 && CombatTileInfo[tile].move_cost < 0xff) {
        DeployMasks[PlacingSide][mask][y][x] = 0;
        return 1;
    }
    return 0;
}

/* the group can move from the dungeon square of the side towards wall_dir */
static int8_t group_can_move(uint8_t wall_dir)
{
    int8_t wx, wy;

    wx = DeployGroupX[PlacingSide] + PartyX;
    wy = DeployGroupY[PlacingSide] + PartyY;
    return GameMode == GM_OVERLAND || CombatWallBetween(wx, wy, wall_dir) != 1;
}

/*
 * PlaceCombatantInSpiral   [$15ad0]
 * Looks for a square for combatant index in the group of his side: the
 * squares go in rings around a starting point (the first ring as long as
 * the side's front, the others up to 11 squares).  When a ring leaves the
 * group, the group moves to one of the next three directions (where no
 * wall is in the way).  Returns 0 when no square was found.  Where the
 * original reads its "placed" flag before ever setting it (a ring that
 * starts outside the group), it starts at 0 here.
 */
int8_t PlaceCombatantInSpiral(int16_t index_word)
{
    uint8_t index = (uint8_t)index_word;
    int8_t placed = 0;
    int8_t first_ring = 1;
    int8_t failed = 0;
    int8_t out;
    int8_t open;
    uint8_t stage = 1;            /* 1 start of a ring, 2 and 3 its two sides */
    uint8_t ring = 0;
    uint8_t alt = 0;              /* how many times the group moved */
    uint8_t dir, d, k, wall_dir;
    int8_t dx, dy;
    int8_t gx, gy;                /* the group, in dungeon squares */
    int8_t ring_x, ring_y;        /* corner of the ring */
    int8_t x, y;
    uint8_t side_len, steps;

    gx = DeployGroupX[PlacingSide];
    gy = DeployGroupY[PlacingSide];
    do {
        dir = DeployRingDirs[DeployGroupDir[PlacingSide]][alt] / 2;
        switch (stage) {
        case 1:
            d = CombatFacingOfDir[(dir + 2) % 4];
            dx = DirDX[d];
            dy = DirDY[d];
            ring_x = dx * ring + DeployRingStartX[alt > 0][dir];
            ring_y = dy * ring + DeployRingStartY[alt > 0][dir];
            x = ring_x;
            y = ring_y;
            side_len = 1;
            stage = 2;
            steps = 1;
            break;
        case 2:
            d = CombatFacingOfDir[(dir + 1) % 4];
            dx = DirDX[d];
            dy = DirDY[d];
            x = dx * side_len + ring_x;
            y = dy * side_len + ring_y;
            stage = 3;
            steps++;
            break;
        case 3:
            d = CombatFacingOfDir[(dir + 3) % 4];
            dx = DirDX[d];
            dy = DirDY[d];
            x = dx * side_len + ring_x;
            y = dy * side_len + ring_y;
            stage = 2;
            side_len++;
            steps++;
            break;
        }
        out = (x < 0 || y < 0 || x > DEPLOY_W - 1 || y > DEPLOY_H - 1);

        if (stage > 1 &&
            ((out && !OutsideDeployGrid(x, y)) ||
             (first_ring ? steps >= (int8_t)DeployFirstRing[PlacingSide] : steps > 11))) {
            /* next ring; the party, deployed diagonally, skips the first
             * ring if a wall-free way leads out of its square */
            ring++;
            if (PlacingSide == 0 && IsOdd((int8_t)DeployGroupDir[0]) && alt == 0 && ring == 1) {
                open = 0;
                for (k = 1; k <= 3; k++) {
                    wall_dir = DeployMoveDirs[DeployGroupDir[PlacingSide]][k];
                    if (group_can_move(wall_dir))
                        open = 1;
                }
                if (open)
                    ring++;
            }
            stage = 1;
            first_ring = 0;
        }

        if (out && OutsideDeployGrid(x, y)) {
            /* the group is full: move it */
            placed = 0;
            stage = 0;
            while (alt < 3 && stage != 1) {
                alt++;
                wall_dir = DeployMoveDirs[DeployGroupDir[PlacingSide]][alt];
                if (group_can_move(wall_dir)) {
                    gx = DeployGroupX[PlacingSide] + DirDX[wall_dir];
                    gy = DeployGroupY[PlacingSide] + DirDY[wall_dir];
                    ring = 0;
                    stage = 1;
                }
            }
            if (stage != 1)
                failed = 1;
        }
        if (!out)
            placed = TryPlaceCombatant(index, x, y, gx, gy, alt);
    } while (!placed && !failed);
    return !failed;
}

/*
 * SetupDeployGroups   [$15fd8]
 * When the party faces a new way: the enemies' group goes in front of
 * the party's at the encounter distance (1 when it is 0 and the party
 * turned), and the deployment masks of both sides are made from the
 * shapes of their directions.
 */
void SetupDeployGroups(void)
{
    uint8_t distance;
    int8_t side;
    uint8_t mask;

    if (GameVars->encounter_distance == 0 && PartyFacing != SavedPartyFacing)
        distance = 1;
    else
        distance = GameVars->encounter_distance;
    if (PartyFacing == DeployFacing)
        return;
    DeployFacing = PartyFacing;
    DeployGroupDir[0] = PartyFacing / 2;
    DeployGroupX[1] = DirDX[PartyFacing] * distance + DeployGroupX[0];
    DeployGroupY[1] = DirDY[PartyFacing] * distance + DeployGroupY[0];
    DeployGroupDir[1] = ((PartyFacing + 4) % 8) / 2;
    for (side = 0; side <= 1; side++) {
        for (mask = 0; mask < DEPLOY_MASKS; mask++) {
            if (mask == 1)
                DeployShape = 4;
            else
                DeployShape = DeployGroupDir[side];
            for (DeployRow = 0; DeployRow < DEPLOY_H; DeployRow++) {
                for (DeployCol = 0; DeployCol < DEPLOY_W; DeployCol++) {
                    if (DeployShapes[DeployShape][DeployRow].first > DeployCol ||
                        DeployShapes[DeployShape][DeployRow].last < DeployCol)
                        DeployMasks[side][mask][DeployRow][DeployCol] = 0;
                    else
                        DeployMasks[side][mask][DeployRow][DeployCol] = 1;
                }
            }
        }
    }
}

/* the combatant lies on the map as a body (dead) or a statue (petrified) */
static void lay_body(struct Player *pl)
{
    DeployCol = (int8_t)CombatantPos[PlacingIndex].x;
    DeployRow = (int8_t)CombatantPos[PlacingIndex].y;
    BodyCount++;
    Bodies[BodyCount].cell = CombatCellWithOverlays(DeployCol, DeployRow);
    Combatants.map->cell[DeployRow][DeployCol] =
        (pl->status == STATUS_PETRIFIED) ? TILE_STATUE : TILE_BODY;
    Bodies[BodyCount].pl = pl;
    Bodies[BodyCount].x = DeployCol;
    Bodies[BodyCount].y = DeployRow;
}

/*
 * PlaceCombatants   [$16196]
 * Places all the combatants in list order.  With enemies coming from
 * several directions (EnemyDirections) each enemy goes to the next of
 * them in turn; the front of each enemy group holds its share.
 */
void PlaceCombatants(void)
{
    struct Player *pl, *prev;
    uint8_t directions;
    uint8_t facing;

    SavedPartyFacing = PartyFacing;
    DeployFacing = 0xff;
    EnemyDeployDir = 0;
    CountCombatSides();
    for (PlacingIndex = 1; PlacingIndex <= MAX_COMBATANTS; PlacingIndex++)
        CombatantPos[PlacingIndex].size = 0;
    SetMem(CombatOccupancy, sizeof(CombatOccupancy), 0);
    DeployGroupX[0] = 0;
    DeployGroupY[0] = 0;
    DeployFirstRing[0] = (SideCounts + 1) / 2;
    directions = 0;
    if ((EnemyDirections & 0xf) == 0) {
        directions++;
    } else {
        if (EnemyDirections & 1)
            directions++;
        if (EnemyDirections & 2)
            directions++;
        if (EnemyDirections & 4)
            directions++;
        if (EnemyDirections & 8)
            directions++;
    }
    directions *= 2;
    DeployFirstRing[1] = (int16_t)(EnemySideCount + directions - 1) / (int16_t)directions;
    SetupDeployGroups();

    PlacingIndex = 1;
    CombatantCount = 1;
    prev = PartyList;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        FlushKeyboard();
        COMBATANT(PlacingIndex) = pl;
        PlacingSide = pl->combat_side;
        CombatantPos[PlacingIndex].index = PlacingIndex;
        CombatantPos[PlacingIndex].size = pl->combat_size & 7;
        if (EnemyDirections) {
            if (pl->combat_side == 0) {
                PartyFacing = SavedPartyFacing;
            } else {
                do {
                    EnemyDeployDir = (EnemyDeployDir + 1) & 3;
                } while (!((1 << EnemyDeployDir) & EnemyDirections));
                PartyFacing = EnemyDeployDir * 2;
            }
            SetupDeployGroups();
        }
        facing = PartyFacing;
        if (pl->combat_side == 1)
            facing = (facing + 4) % 8;
        pl->turn->facing = CombatFacingOfDir[facing / 2];

        if (PlaceCombatantInSpiral(PlacingIndex)) {
            prev = pl;
            if (!pl->active) {
                CombatantPos[PlacingIndex].size = 0;
                if (!pl->turn->not_party && pl->status != STATUS_GONE)
                    lay_body(pl);
            }
            if (pl->status == STATUS_FLED) {
                pl->active = 0;
                CombatantPos[PlacingIndex].size = 0;
            }
            RebuildOccupancy();
            PlacingIndex++;
            CombatantCount++;
        } else {
            CombatantPos[PlacingIndex].size = 0;
            if (pl->turn->not_party == 1) {
                /* a summoned creature with no room: it goes */
                COMBATANT(PlacingIndex) = NULL;
                CurrentPlayer = pl;
                RemoveCurrentMember(1, 0);
                pl = prev;
            } else {
                prev = pl;
                PlacingIndex++;
                CombatantCount++;
            }
        }
    }
    prev->next = NULL;
    PartyFacing = SavedPartyFacing;
}

/*
 * StartCombat   [$16506]
 * Resets the state of the combat, loads the map, makes the combatants and
 * places them, centres the view on the first member and gives every
 * combatant the start-of-combat event.
 */
void StartCombat(void)
{
    struct Player *pl;          /* its address goes to TriggerEvent */

    ViewRedrawFlag = 0;
    CombatJustEnded = 0;
    SwitchDisplayMode(4);
    BigPicId = 0xff;
    GameMode = GM_EXPLORE;
    ClearStatusLine();
    GameMode = GM_COMBAT;
    PrintAt(0, 0x18, 10, 0, (int32_t)MsgBattleBegins);
    MagicOn = 0;
    CombatRound = 0;
    CombatEndRound = 15;
    HitRollValue = 0;
    BodyCount = 0;
    CloudList = NULL;
    LastThrownItem = 0;
    ClearMem((int32_t)&Bodies[1], 8 * sizeof(struct Body));
    GameVars->attacked_friendly = 0;
    LoadCombatBackdrop();
    FlushKeyboard();
    InitCombatants();
    FlushKeyboard();
    PlaceCombatants();
    FlushKeyboard();
    Combatants.map->view_x = (int8_t)CombatantX(PartyList) - 3;
    Combatants.map->view_y = (int8_t)CombatantY(PartyList) - 3;
    CenterViewOnCursor();
    SetCurrentPicture(NULL);
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        pl->turn->turned_undead = 0;
        TriggerEvent(EVENT_COMBAT_TURN, (uint8_t *)&pl);
    }
    ComputeEnemyStrength();
    UnusedCombatFlag1 = 0;
    UnusedCombatFlag2 = 0;
    GameMode = GM_COMBAT;
    MenuHasKeys = 0;
    CastingSpell = 0;
}

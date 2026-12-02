/* load_sprite.c - module m2051a ($2051A-$20714) of the original program.
 *
 * Encounters of the ECL scripts: loading a monster record, how many free
 * squares there are between the party and an approaching monster, and the
 * sprite and close-up picture of the encounter.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t GameMode;                  /* $75B12 */
extern uint8_t ScreenRedrawn;                 /* $76EA2: a big picture replaces the 3D view */
extern uint8_t YesNoKeys;                 /* $772B6: the close-up picture is shown */
extern uint8_t PlayerPool[];              /* $772D2: pool of the Player records */
extern uint8_t AreaViewMode;              /* $77432 */
extern uint8_t EventPictureShown;                 /* $77433: the picture frame must be redrawn */
extern uint8_t EventPicture[];            /* $77434 */
extern uint8_t EncounterSpriteLoaded;                 /* $7743A: an encounter sprite is loaded */

extern __far char SpriteFileName[];     /* $2070A base name of the sprite files */
extern __far char PicFileName[];        /* $20710 base name of the picture files */

/* facings (PartyFacing), in eighths of a turn */
#define FACING_NORTH    0
#define FACING_EAST     2
#define FACING_SOUTH    4
#define FACING_WEST     6

#define PLAYER_SIZE     0x194

/*
 * LoadMonster   [$2051a]
 * Allocates a Player record for monster number id and reads it from the
 * monster file; *items and *effects receive its lists.
 * (The three outputs are pointers to Player*, Item*, Effect* variables.)
 */
void LoadMonster(int16_t id, uint8_t *monster, uint8_t *items, uint8_t *effects)
{
    Player **pl = (Player **)monster;

    *pl = NULL;
    PoolAlloc(monster, PLAYER_SIZE, PlayerPool);
    ReadMonsterRecord((uint8_t)id, 0, *pl);
    *(Item **)items = (*pl)->items;
    *(Effect **)effects = (*pl)->effects;
}

/*
 * FreeStepsInDirection   [$20560]
 * Squares (0..2) a monster can come forward from x,y looking along
 * facing before hitting a wall.  Outdoors it is always 2, also stored as
 * the starting distance of the encounter.
 */
int8_t FreeStepsInDirection(int16_t x, int16_t y, int16_t facing)
{
    uint8_t px = (uint8_t)x, py = (uint8_t)y, dir = (uint8_t)facing;
    uint8_t step = 0;
    uint8_t blocked = 0;
    uint8_t free_steps = 0;

    if (GameVars->dungeon_area == 0) {
        free_steps = 2;
        GameVars->encounter_distance_start = 2;
    } else {
        while (step < 2 && !blocked) {
            if (WallType(px, py, dir) != 0) {
                blocked = 1;
                continue;
            }
            free_steps = ++step;
            switch (dir) {
            case FACING_NORTH: py--; break;
            case FACING_EAST:  px++; break;
            case FACING_SOUTH: py++; break;
            case FACING_WEST:  px--; break;
            }
        }
    }
    return (int8_t)free_steps;
}

/*
 * LoadSprite   [$20608]
 * Shows the encounter: in a dungeon the sprite of the monster at the given
 * distance (loaded once), then, when it is close (distance 0) or there is
 * no sprite, its picture in the frame.  shown[0]: sprite loaded, shown[1]:
 * picture shown.  $FF means no sprite / no picture.
 */
void LoadSprite(int16_t sprite, int16_t picture, int16_t distance, uint8_t *shown)
{
    uint8_t spr = (uint8_t)sprite, pic = (uint8_t)picture, dist = (uint8_t)distance;
    uint8_t frame = dist + 1;

    if (!shown[1] && spr != 0xff) {
        if (!shown[0]) {
            if (AreaViewMode) {
                AreaViewMode = 0;
                ScreenRedrawn = 1;
                EventPictureShown = 1;
                RedrawView();
            }
            if (GameVars->dungeon_area) {
                LoadPicFile((uint8_t *)SpriteFileName, spr, 1, EventPicture);
                shown[0] = 1;
                EncounterSpriteLoaded = 1;
            }
        } else {
            ScreenRedrawn = 1;
            RedrawView();
        }
        if (GameMode == GM_EXPLORE)
            Show3DSprite(frame);
    }
    if (!shown[1] && pic != 0xff && (dist == 0 || spr == 0xff) && GameMode == GM_EXPLORE) {
        YesNoKeys = 1;
        LoadPicFile((uint8_t *)PicFileName, pic, 0, EventPicture);
        shown[1] = 1;
        DrawPicFrame(3, 3, 1, 0);
        EventPictureShown = 1;
        DrawPicFrame(3, 3, 1, 0);
    }
}

/* load_wall_set.c - module m4bcde ($4BCDE-$4BD9A) of the original program.
 *
 * Loading a wall set (the wall definitions of up to three sets are kept
 * side by side, $30C bytes each) with its map icons and backdrop, and
 * freeing the backdrop pictures.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define WALL_SET_SIZE       (WALLS_PER_SET * WALL_SYMBOLS)   /* $30C */
#define LOAD_GROUP_WALLS    0x32

extern struct WallDef *WallDefs;        /* $77D78 */
extern uint8_t *BackdropPicture;          /* $779EC */
extern uint8_t *SkyGroundPicture;         /* $779F0 */
extern int8_t SkyGroundFrame;             /* $779F4 */
extern int16_t CurrentWallSet;             /* $75F2C */

extern int16_t CurrentWallSet2;         /* $75F2E slot the current wall set went into */
extern uint8_t EventPictureShown;           /* $77433 */

extern __far char StrWallDefs[];        /* $4BD90 name of the wall definition files */

/*
 * FreeBackdrop   [$4bcde]
 */
void FreeBackdrop(void)
{
    FreePicture((uint8_t *)&BackdropPicture);
    FreePicture((uint8_t *)&SkyGroundPicture);
    SkyGroundFrame = 0;
}

/*
 * LoadWallSet   [$4bcf6]
 * Loads wall set 'wall_set' into slot 'slot' of the wall definitions.
 */
void LoadWallSet(int16_t wall_set, int16_t slot)
{
    uint16_t size;
    uint16_t counted;
    int16_t sets;

    SetLoadGroup(LOAD_GROUP_WALLS);
    LoadDataFile((uint8_t *)StrWallDefs, 0, 0, (uint8_t)wall_set, (uint8_t *)&size,
                 (uint8_t *)&WallDefs[(uint8_t)slot * WALLS_PER_SET]);
    /* the original counts the sets in the file and forgets the count */
    counted = 0;
    sets = 1;
    do {
        counted += WALL_SET_SIZE;
        sets++;
    } while (counted < size);
    LoadMapIconSet((uint8_t)wall_set, (uint8_t)slot);
    EventPictureShown = 1;
    LoadBackdrop((uint8_t)wall_set);
    BackdropHookNop();          /* the original passes $20, $73 and the picture data */
    CurrentWallSet = (uint8_t)wall_set;
    CurrentWallSet2 = (uint8_t)slot;
}

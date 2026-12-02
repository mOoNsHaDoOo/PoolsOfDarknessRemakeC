/* read_save_game.c - module m368dc ($368DC-$36B78) of the original program.
 *
 * Loading a saved game: the game state, the position of the party, the
 * game mode and the wall sets, then the characters one after the other;
 * afterwards the pictures of the party, of the area and the frame are
 * loaded again.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define PLAYER_SIZE      0x194
#define GAMEVARS_SAVED   0x400   /* bytes of GameVars saved (from +1) */
#define POSITION_SIZE    6       /* PartyX and the bytes after it */
#define CONTROL_NPC      0x80
#define AREA_STYLE_FRAME0 4      /* this area style uses frame 0 */
#define FILE_SAVE_GAME   'S'     /* LoadFromDisk: kind of file */

extern uint8_t PartyX[POSITION_SIZE];      /* $75F20 x, y, facing ... of the party */
extern uint8_t PrevGameMode;               /* $7743C */
extern uint8_t GameMode;                   /* $75B12 */
extern int16_t  CurrentWallSet;             /* $75F2C wall sets of the area (0: none) */
extern int16_t  CurrentWallSet2;          /* $75F2E second wall set */
extern uint8_t GameLoaded;                /* $77A72 set once a saved game is read */
extern struct Player *LoadTarget;    /* $74E24 the record ReadCharacterFile fills */
extern uint8_t PlayerPool[];               /* $772D2 */
extern uint8_t PrevAreaStyle;              /* $77AE8 */
extern uint8_t SaveSlotLetter;             /* $77AE9 */
extern uint8_t VaultSlot;                  /* $779E0 */
extern uint8_t AreaStyleBigPics[];         /* $71FA3 big picture of each area style */

extern __far char CombatPicPrefix2[];    /* $36B72 prefix of the combat picture files */

/*
 * ReadSaveGame   [$368dc]
 * Reads the saved game from the open file (called by LoadFromDisk); the
 * party is rebuilt from the characters in the file.  Returns true when
 * everything was read.
 */
int16_t ReadSaveGame(int16_t file)
{
    int8_t failed;
    int16_t members, i;
    Player *pl;

    failed  = FileRead(file, (int32_t)&GameVars->monster_hit_bonus, GAMEVARS_SAVED) != GAMEVARS_SAVED;
    failed |= FileRead(file, (int32_t)PartyX, POSITION_SIZE) != POSITION_SIZE;
    failed |= FileRead(file, (int32_t)&PrevGameMode, 1) != 1;
    failed |= FileRead(file, (int32_t)&GameMode, 1) != 1;
    failed |= FileRead(file, (int32_t)&CurrentWallSet, 2) != 2;
    failed |= FileRead(file, (int32_t)&CurrentWallSet2, 2) != 2;
    failed |= FileRead(file, (int32_t)&members, 2) != 2;

    GameLoaded = 1;
    GameVars->party_count = 0;
    for (i = 0; i < members && !failed; i++) {
        PoolAlloc((uint8_t *)&pl, PLAYER_SIZE, PlayerPool);
        LoadTarget = pl;
        failed |= !ReadCharacterFile(file);
        if (failed) {
            PoolFree((int32_t)pl, PLAYER_SIZE, PlayerPool);
        } else {
            RecalcStats(pl);
            AddToParty(pl);
        }
    }
    CurrentPlayer = PartyList;
    return !failed;
}

/*
 * LoadSavedGame   [$36a78]
 * Loads the game saved in file_name, then the icons of the characters
 * (the combat pictures of the NPCs), the big picture of the area or its
 * map and wall sets, and the screen frame when the area style changed.
 */
void LoadSavedGame(int32_t file_name)
{
    PrevAreaStyle = GameVars->area_style;
    VaultSlot = SaveSlotLetter;
    LoadFromDisk(FILE_SAVE_GAME, (uint8_t *)file_name, 0, (uint8_t *)ReadSaveGame);

    for (; CurrentPlayer != NULL; CurrentPlayer = CurrentPlayer->next) {
        if (CurrentPlayer->control < CONTROL_NPC)
            LoadCharacterIcon(1);
        else
            LoadCombatSprites((uint8_t *)CombatPicPrefix2, CurrentPlayer->id, CurrentPlayer->icon_slot);
    }
    CurrentPlayer = PartyList;

    if (!GameVars->dungeon_area) {
        LoadBigPic(AreaStyleBigPics[GameVars->area_style]);
    } else if (CurrentWallSet > 0) {
        LoadAreaMap(GameVars->area_map_request);
        LoadWallSet(CurrentWallSet, CurrentWallSet2);
    }

    if (PrevAreaStyle != GameVars->area_style) {
        if (GameVars->area_style == AREA_STYLE_FRAME0)
            LoadFrame(0);
        else
            LoadFrame(GameVars->area_style);
    }
}

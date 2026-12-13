/* reset_game_state.c - module m2dbf8 ($2DBF8-$2DDC0) of the original program.
 *
 * The game state of a new game (before a saved game is loaded or a new
 * party starts) and the loading of ITEM.DAT, the data of the items.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char NameItemDat[];        /* $2DDB6 */



/* other state without a name yet (also set by InitGame) */

/* data without a name before (names given for this module) */

/*
 * ResetGameState   [$2dbf8]
 * Clears the ECL variables and the program and gives the game state the
 * values of a new game (as InitGame, but facing 2 and without touching
 * the pictures).
 */
void ResetGameState(void)
{
    SetMem(&GameVars->monster_hit_bonus, GAMEVARS_SAVED, 0);  /* ECL variables from 1 */
    GameVars->difficulty = 3;
    GameVars->dungeon_area = 1;
    GameVars->current_area = 0;
    VaultSlot = VAULT_NONE;
    GameVars->print_colour = 11;
    SetMem(&EclCode[ECL_BASE], 0x1e00, 0);
    SetMem(&PartyX, POSITION_SIZE, 0);
    PartyX = 7;
    PartyY = 13;
    PartyFacing = DIR_EAST;
    PartyListKeys = 1;
    ClearMem(&CurrentWallSet, 4);   /* and CurrentWallSet2 */
    CombatJustEnded = 1;
    GameJustLoaded = 0;
    RestEncounterCounter = 0;
    PartyList = NULL;
    CurrentPlayer = NULL;
    PartyRowToRedraw = NULL;
    EclPC = ECL_BASE;
    GameVars->game_speed = 4;
    AreaViewMode = 0;
    GameVars->party_count = 0;
    LoadedPictures[0].id = 0;             /* the original stores the word 1 */
    LoadedPictures[0].loaded = 1;
    RestInProgress = 0;
    SavedGameFlags = 0;
    TextBoxCleared = 0;
    PrintReturnPending = 0;
    YesNoKeys = 0;
    PartyGone = 0;
    EncounterSpriteLoaded = 0;
    ReadingRecord = 0;
    LoadedPicFileName[0] = '\0';
    CampPicFileName[0] = '\0';
    LoadedPicId = NO_PICTURE;
    SavedPicIndex = 0xff;
    GameSaved = 0;
    Unused77A26 = 0xe8;
    Unused77A27 = 0xdb;
    Unused77A04 = 0;
    TurnIsVisible = 1;
    BigPicId = NO_PICTURE;
    ClearStatusLine();
    MenuSelection = 1;
    GameMode = GM_EXPLORE;
    PrevGameMode = GM_PARTY_MENU;
    EffectHandlersDisabled = 0;
    Unused77A01 = 0;
    UnusedCombatFlag1 = 0;
    UnusedCombatFlag2 = 0;
    MenuHasKeys = 0;
    PrevKeyToStart = 0;
    PlayerChoiceMode = 0;
    PartyListHidden = 0;
    StudyState.year_passed = 0;
    MonstersLoaded = 0;
}

/*
 * ReadItemDataBlock   [$2dd50]
 * Loader of ITEM.DAT (see LoadFromDisk): the block is filled with $FF,
 * the file fills the records from 1 on (record 0 stays empty); true when the whole file was read.
 */
int16_t ReadItemDataBlock(int16_t file)
{
    SetMem(ItemDataBlock, ITEM_RECORDS * sizeof(struct ItemRecord), 0xff);
    return FileRead(file, &ItemDataBlock[1], ITEM_FILE_SIZE) == ITEM_FILE_SIZE;
}

/*
 * LoadItemData   [$2dd8c]
 * Loads the item data file from the game disk into ItemDataBlock.
 */
void LoadItemData(void)
{
    char file_name[21];

    strcpy(file_name, NameItemDat);
    LoadFromDisk(DISK_1, file_name, FILE_READ, (FileCallback)ReadItemDataBlock);
}

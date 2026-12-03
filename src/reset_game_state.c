/* reset_game_state.c - module m2dbf8 ($2DBF8-$2DDC0) of the original program.
 *
 * The game state of a new game (before a saved game is loaded or a new
 * party starts) and the loading of ITEM.DAT, the data of the items.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char NameItemDat[];        /* $2DDB6 */

#define DISK_GROUP          0x31

extern uint8_t *EclCode;                /* $76EA6 ECL program, indexed by ECL address */
extern struct ItemRecord *ItemDataBlock; /* $76E96 records of ITEM.DAT */

extern uint8_t PartyX;                  /* $75F20 */
extern uint8_t PartyY;                  /* $75F21 */
extern uint8_t PartyFacing;             /* $75F22 */
extern uint8_t CurrentWallSet[];        /* $75F2C */
extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t GameMode;                /* $75B12 GM_ constants */
extern uint8_t PrevGameMode;            /* $7743C */
extern uint8_t AreaViewMode;            /* $77432 */
extern uint8_t GameJustLoaded;          /* $772D0 */
extern uint8_t SavedGameFlags;          /* $77A09 */
extern uint8_t RestInProgress;          /* $75B8A */
extern uint16_t RestEncounterCounter;   /* $75B8C */
extern uint8_t PartyGone;               /* $75B43 */
extern uint8_t MonstersLoaded;          /* $779CC */
extern uint8_t EffectHandlersDisabled;  /* $77703 */
extern uint8_t VaultSlot;               /* $779E0 */
extern char LoadedPicFileName[];        /* $75B16 */
extern uint8_t LoadedPicId;             /* $75B40 */
extern uint8_t SavedPicIndex;           /* $75B41 */
extern uint8_t BigPicId;                /* $76951 */
extern struct LoadedPicture LoadedPictures[3]; /* $77A48 */

/* other state without a name yet (also set by InitGame) */
extern int32_t  PartyRowToRedraw;
extern uint8_t PartyListKeys, CombatJustEnded, TurnIsVisible, YesNoKeys, EncounterSpriteLoaded;
extern uint8_t ReadingRecord, CampPicFileName, GameSaved;
extern uint8_t UnusedCombatFlag1, UnusedCombatFlag2, MenuHasKeys, PrevKeyToStart, PartyListHidden, StudyState;

/* data without a name before (names given for this module) */
extern uint8_t Unused77A01;             /* $77A01 only cleared at the start */
extern uint8_t Unused77A04;             /* $77A04 only cleared at the start */
extern uint8_t PrintReturnPending;      /* $77A07 cleared by PRINT RETURN */
extern uint8_t TextBoxCleared;          /* $77A08 set by CLEAR BOX, cleared by EXIT */
extern uint8_t Unused77A26;             /* $77A26 only set at the start */
extern uint8_t Unused77A27;             /* $77A27 only set at the start */

/*
 * ResetGameState   [$2dbf8]
 * Clears the ECL variables and the program and gives the game state the
 * values of a new game (as InitGame, but facing 2 and without touching
 * the pictures).
 */
void ResetGameState(void)
{
    SetMem((uint8_t *)&GameVars->monster_hit_bonus, 0x400, 0);  /* ECL variables from 1 */
    GameVars->difficulty = 3;
    GameVars->dungeon_area = 1;
    GameVars->current_area = 0;
    VaultSlot = 0x5a;
    GameVars->print_colour = 11;
    SetMem(&EclCode[ECL_BASE], 0x1e00, 0);
    SetMem(&PartyX, 6, 0);
    PartyX = 7;
    PartyY = 13;
    PartyFacing = 2;
    PartyListKeys = 1;
    ClearMem((int32_t)CurrentWallSet, 4);
    CombatJustEnded = 1;
    GameJustLoaded = 0;
    RestEncounterCounter = 0;
    PartyList = NULL;
    CurrentPlayer = NULL;
    PartyRowToRedraw = 0;
    EclPC = 0x8000;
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
    CampPicFileName = 0;
    LoadedPicId = 0xff;
    SavedPicIndex = 0xff;
    GameSaved = 0;
    Unused77A26 = 0xe8;
    Unused77A27 = 0xdb;
    Unused77A04 = 0;
    TurnIsVisible = 1;
    BigPicId = 0xff;
    ClearStatusLine();
    MenuSelection = 1;
    GameMode = GM_EXPLORE;
    PrevGameMode = 0;
    EffectHandlersDisabled = 0;
    Unused77A01 = 0;
    UnusedCombatFlag1 = 0;
    UnusedCombatFlag2 = 0;
    MenuHasKeys = 0;
    PrevKeyToStart = 0;
    PlayerChoiceMode = 0;
    PartyListHidden = 0;
    StudyState = 0;
    MonstersLoaded = 0;
}

/*
 * ReadItemDataBlock   [$2dd50]
 * Loader of ITEM.DAT (see LoadFromDisk): the block is filled with $FF,
 * the file fills the records from 1 on (record 0 stays empty); true when the whole file was read.
 */
int16_t ReadItemDataBlock(int16_t file)
{
    SetMem((uint8_t *)ItemDataBlock, ITEM_RECORDS * sizeof(struct ItemRecord), 0xff);
    return FileRead(file, (int32_t)&ItemDataBlock[1], ITEM_FILE_SIZE) == ITEM_FILE_SIZE;
}

/*
 * LoadItemData   [$2dd8c]
 */
void LoadItemData(void)
{
    char file_name[21];

    strcpy(file_name, NameItemDat);
    LoadFromDisk(DISK_GROUP, (uint8_t *)file_name, 0, (uint8_t *)ReadItemDataBlock);
}

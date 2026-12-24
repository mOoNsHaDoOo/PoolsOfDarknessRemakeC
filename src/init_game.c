/* init_game.c - module m2d78a ($2D78A-$2DBF8) of the original program.
 *
 * Start of the game: the memory blocks and object pools are allocated,
 * then every global of the game state gets its initial value, the combat
 * sprites are copied into the combat icon picture and the item types are
 * read from ITEMS.DAT.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* strings of this module (code hunk) */
extern __far char FmtSpaceString[];     /* $2D7C4 a space before a string */
extern __far char NamePalette[];        /* $2DBC6 palette file */
extern __far char MsgLoadingWait[];     /* $2DBCA */
extern __far char NameTileLibrary[];    /* $2DBE0 */
extern __far char NameComSpr[];         /* $2DBE7 picture with the combat sprites */
extern __far char NameItemsDat[];       /* $2DBEE file of the item types */

#define ITEM_TYPES_SIZE     0x800       /* bytes of ITEMS.DAT */

/* pictures */
extern struct PictureSlot *ComSprPicture; /* $77AD4 */

/* variables the game never reads */
extern int32_t Unused779FA;             /* $779FA only cleared by InitGame */
extern uint8_t Unused77A76[];           /* $77A76 36 bytes cleared by InitGame */
extern uint8_t Unused77A9A[];           /* $77A9A 32 bytes cleared by InitGame */
extern int32_t Unused77AD8;             /* $77AD8 only cleared by InitGame */
extern int32_t Unused77ADC;             /* $77ADC only cleared by InitGame */

/*
 * PadLeft   [$2d78a]
 * Puts spaces before the text until it is width characters long.
 */
void PadLeft(char *text, int16_t width)
{
    while (StrLength(text) < (uint8_t)width)
        strcpy(text, FormatText(FmtSpaceString, text));
}

/*
 * ReadItemTypes   [$2d7c8]
 * Loader of ITEMS.DAT (see LoadFromDisk): true when the whole table was
 * read.
 */
int16_t ReadItemTypes(int16_t file)
{
    return FileRead(file, ItemTypes, ITEM_TYPES_SIZE) == ITEM_TYPES_SIZE;
}

/*
 * AllocGameMemory   [$2d7f2]
 * The blocks and pools the game keeps for its whole life.  GameVars and
 * EclCode point before their blocks: ECL variable 1 is the first byte of
 * GameVars, ECL address $8000 the first byte of the program.
 */
void AllocGameMemory(void)
{
    AllocDBBuffer(0x410);
    InitGadgets(40);
    GameVars = (struct GameVars *)((uint8_t *)AllocBlockShort(0x400) - 1);
    EclCode = (uint8_t *)AllocBlockShort(ECL_MEMORY_SIZE) - ECL_BASE;
    ItemTypes = AllocBlockShort(ITEM_TYPES_SIZE + 0x10);
    AreaTargetGrid = AllocBlockShort(0xab2);
    Combatants.map = AllocBlockShort(0x4ec);
    ItemDataBlock = AllocBlockShort(ITEM_RECORDS * sizeof(struct ItemRecord));
    InitPlayerPool(58);
    InitItemPool(448);
    InitEclStackPool(50);
    InitEffectPool(400);
    InitTextListPool();         /* the original pushes 200, never read */
    InitCloudPool(20);
    InitCombatTurnPool(59);
    AllocViewMemory();
    LoadMusicData();
}

/*
 * InitGame   [$2d8a0]
 * Loads palette, tiles and sounds, installs the handlers and gives the
 * game state its initial values (a new game: no party, difficulty 3,
 * speed 4, exploring, at 7,13 facing north).
 */
void InitGame(void)
{
    uint8_t i;

    LoadFontFile(DISK_1, NamePalette);
    ResetDoubleClickTimer();
    PrintAtColour(0x1fa0, 0x1f40, COLOUR_LIGHT_GREEN, MsgLoadingWait);
    LoadTileLibrary(DISK_1, NameTileLibrary, 0);
    /* the original pushes three words; the fourth one LoadResourcePalette
     * reads is the group (0x31) still on the stack from the call before */
    LoadResourcePalette(0, 0, 0, DISK_1);
    LoadSounds();
    ClearPictureSlots();
    InstallButtonClass();
    InitHookNop();
    InitCheatCode();
    ResetCombatants();

    Unused779FA = 0;
#ifdef POD_HOST
    MapIconSets[0] = NULL;              /* the 4 bytes of the original: a pointer */
#else
    ClearMem(MapIconSets, 4);
#endif
    SetMem(&CombatTilesetPic, sizeof(CombatTilesetPic), 0);  /* the pointer itself */
    SetMem(&GameVars->monster_hit_bonus, 0x400, 0);  /* all the ECL variables, from 1 */
    GameVars->difficulty = 3;
    GameVars->dungeon_area = 1;
    GameVars->current_area = 0;
    VaultSlot = VAULT_NONE;
    GameVars->print_colour = 11;
    SetMem(&EclCode[ECL_BASE], ECL_MEMORY_SIZE, 0);
#ifdef POD_HOST
    BackdropPicture = NULL;             /* two pointers of 4 bytes in the original */
    SkyGroundPicture = NULL;
#else
    ClearMem(&BackdropPicture, 8);    /* and SkyGroundPicture */
#endif
    PrevSkyGroundFrame = 0;
    SkyGroundFrame = 0;
    CreateEmptyPicture(&CombatIconPic, 0x99);
    ClearMem(Unused77A76, 0x24);
    ClearMem(Unused77A9A, 0x20);
    for (i = 1; i <= 2; i++) {
        LoadedPictures[i].id = NO_PICTURE;
        LoadedPictures[i].picture = NULL;
    }
    SetMem(&EventPicture, sizeof(EventPicture), 0);
    BigPicture = NULL;
    TreasureItems = NULL;
    SetMem(&PartyX, POSITION_SIZE, 0);
    PartyX = 7;
    PartyY = 13;
    PartyFacing = DIR_NORTH;
    ClearMem(&CurrentWallSet, 4);   /* and CurrentWallSlot */
    GameLoaded = 1;
    PrintSlowly = 1;
    GameJustLoaded = 0;
    RestEncounterCounter = 0;
    PartyList = NULL;
    CurrentPlayer = NULL;
    LastTradePartner = NULL;
    PartyRowToRedraw = NULL;
    EclPC = ECL_BASE;
    GameVars->game_speed = 4;
    DemoMode = 0;
    AreaViewMode = 0;
    GameVars->party_count = 0;
    LoadedPictures[0].id = 0;             /* the original stores the word 1 */
    LoadedPictures[0].loaded = 1;
    RestInProgress = 0;
    SavedGameFlags = 0;
    TextBoxCleared = 0;
    PrintReturnPending = 0;
    PicCoversView = 0;
    PartyGone = 0;
    EncounterSpriteLoaded = 0;
    ReadingRecord = 0;
    LoadedPicFileName[0] = '\0';
    CampPicFileName[0] = '\0';
    LoadedPicId = NO_PICTURE;
    SavedPicId = 0xff;
    GameSaved = 0;
    Unused77A26 = 0xe8;
    Unused77A27 = 0xdb;
    Unused77A04 = 0;
    PlayerChoiceMode = 0;
    TurnIsVisible = 1;
    BigPicId = NO_PICTURE;
    MenuSelection = 1;
    GameMode = GM_EXPLORE;
    PrevGameMode = GM_PARTY_MENU;
    ItemPowerCall = 0;
    FixingInCamp = 0;
    ViewRedrawFlag = 0;
    MonstersLoaded = 0;
    PartyListHidden = 0;
    ComSprPicture = NULL;
    Unused77AD8 = 0;
    Unused77ADC = 0;
    Unused77A01 = 0;
    UnusedCombatFlag1 = 0;
    UnusedCombatFlag2 = 0;
    MenuHasKeys = 0;
    PrevKeyToStart = 0;
    StudyState.year_passed = 0;

    /* combat icons 15-36 and 52-73 come from the COMSPR picture */
    SetPictureGroup(DISK_1);
    LoadPicture(NameComSpr, -1, 1, 0, &ComSprPicture);
    for (i = 15; i <= 36; i++) {
        CopyGlibEntry(ComSprPicture, i - 15, 1, CombatIconPic, i);
        CopyGlibEntry(ComSprPicture, i + 0x71, 1, CombatIconPic, i + 37);
    }
    FreePicture(&ComSprPicture);

    LoadFromDisk(DISK_1, NameItemsDat, FILE_READ, FUNCTION_AS(FileCallback, ReadItemTypes));
    BackdropShown = 0;
    BackdropChanged = 0;
    InitSpellHandlers();
    InstallEffectHandlers();
    InitMessageWindow();
    SetPartyOrderMoving(0);
    LoadItemData();
}

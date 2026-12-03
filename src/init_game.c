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

/* strings of this module (code hunk) */
extern __far char FmtSpaceString[];     /* $2D7C4 a space before a string */
extern __far char NamePalette[];        /* $2DBC6 palette file */
extern __far char MsgLoadingWait[];     /* $2DBCA */
extern __far char NameTileLibrary[];    /* $2DBE0 */
extern __far char NameComSpr[];         /* $2DBE7 picture with the combat sprites */
extern __far char NameItemsDat[];       /* $2DBEE file of the item types */

#define DISK_GROUP          0x31        /* resource group of the game files */
#define ITEM_TYPES_SIZE     0x800       /* bytes of ITEMS.DAT */

/* memory blocks */
extern uint8_t *EclCode;                /* $76EA6 ECL program, indexed by ECL address ($8000...) */
extern struct ItemType *ItemTypes;      /* $76968 */
extern int32_t AreaTargetGrid;          /* $76E68 */
extern int32_t Combatants;              /* $75E2A */
extern struct ItemRecord *ItemDataBlock; /* $76E96 */

/* pictures */
extern struct LoadedPicture LoadedPictures[3]; /* $77A48 */
extern uint8_t *BigPicture;             /* $77A4A = LoadedPictures[0].picture */
extern uint8_t *CombatIconPic;          /* $77942 */
extern uint8_t *ComSprPicture;          /* $77AD4 */
extern uint8_t CombatTilesetPic[];      /* $75CF4 */
extern uint8_t EventPicture[];          /* $77434 */
extern uint8_t BackdropPicture[];       /* $779EC */
extern uint8_t MapIconSets[];           /* $77A5C */
extern uint8_t CurrentWallSet[];        /* $75F2C */
extern char LoadedPicFileName[];        /* $75B16 */
extern uint8_t LoadedPicId;             /* $75B40 */
extern uint8_t SavedPicIndex;           /* $75B41 */
extern uint8_t BigPicId;                /* $76951 */
extern uint8_t SkyGroundFrame;          /* $779F4 */
extern uint8_t BackdropChanged;         /* $779F7 */

/* position and modes */
extern uint8_t PartyX;                  /* $75F20 */
extern uint8_t PartyY;                  /* $75F21 */
extern uint8_t PartyFacing;             /* $75F22 */
extern uint16_t EclPC;                  /* $76EA4 */
extern uint8_t GameMode;                /* $75B12 GM_ constants */
extern uint8_t PrevGameMode;            /* $7743C */
extern uint8_t DemoMode;                /* $75E23 */
extern uint8_t AreaViewMode;            /* $77432 */
extern uint8_t GameJustLoaded;          /* $772D0 */
extern uint8_t SavedGameFlags;          /* $77A09 */
extern uint8_t RestInProgress;          /* $75B8A */
extern uint16_t RestEncounterCounter;   /* $75B8C */
extern uint8_t PartyGone;               /* $75B43 */
extern uint8_t MonstersLoaded;          /* $779CC */
extern uint8_t EffectHandlersDisabled;  /* $77703 */
extern uint8_t VaultSlot;               /* $779E0 */
extern struct Item *TreasureItems;      /* $76C4C */

/* other state without a name yet */
extern int32_t  LastTradePartner, PartyRowToRedraw;
extern uint8_t PrevSkyGroundFrame, BackdropShown, GameLoaded, CombatJustEnded, TurnIsVisible;
extern uint8_t YesNoKeys, EncounterSpriteLoaded, ReadingRecord, CampPicFileName, GameSaved;
extern uint8_t FixingInCamp, ViewRedrawFlag, PartyListHidden;
extern uint8_t UnusedCombatFlag1, UnusedCombatFlag2, MenuHasKeys, PrevKeyToStart, StudyState;

/* data without a name before (names given for this module) */
extern int32_t Unused779FA;             /* $779FA only cleared by InitGame */
extern uint8_t Unused77A01;             /* $77A01 only cleared at the start */
extern uint8_t Unused77A04;             /* $77A04 only cleared at the start */
extern uint8_t PrintReturnPending;      /* $77A07 cleared by PRINT RETURN */
extern uint8_t TextBoxCleared;          /* $77A08 set by CLEAR BOX, cleared by EXIT */
extern uint8_t Unused77A26;             /* $77A26 only set at the start */
extern uint8_t Unused77A27;             /* $77A27 only set at the start */
extern uint8_t Unused77A76[];           /* $77A76 36 bytes cleared by InitGame */
extern uint8_t Unused77A9A[];           /* $77A9A 32 bytes cleared by InitGame */
extern int32_t Unused77AD8;             /* $77AD8 only cleared by InitGame */
extern int32_t Unused77ADC;             /* $77ADC only cleared by InitGame */

/*
 * PadLeft   [$2d78a]
 * Puts spaces before the text until it is width characters long.
 */
void PadLeft(uint8_t *text, int16_t width)
{
    while (StrLength((int32_t)text) < (uint8_t)width)
        strcpy((char *)text, (char *)FormatText((int32_t)FmtSpaceString, text));
}

/*
 * ReadItemTypes   [$2d7c8]
 * Loader of ITEMS.DAT (see LoadFromDisk): true when the whole table was
 * read.
 */
int16_t ReadItemTypes(int16_t file)
{
    return FileRead(file, (int32_t)ItemTypes, ITEM_TYPES_SIZE) == ITEM_TYPES_SIZE;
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
    GameVars = (struct GameVars *)(AllocBlockShort(0x400) - 1);
    EclCode = (uint8_t *)(AllocBlockShort(0x1e00) - ECL_BASE);
    ItemTypes = (struct ItemType *)AllocBlockShort(ITEM_TYPES_SIZE + 0x10);
    AreaTargetGrid = AllocBlockShort(0xab2);
    Combatants = AllocBlockShort(0x4ec);
    ItemDataBlock = (struct ItemRecord *)AllocBlockShort(ITEM_RECORDS * sizeof(struct ItemRecord));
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

    LoadPaletteFile(DISK_GROUP, (int32_t)NamePalette);
    ResetDoubleClickTimer();
    PrintAtColour(0x1fa0, 0x1f40, 11, (int32_t)MsgLoadingWait);
    LoadTileLibrary(DISK_GROUP, (int32_t)NameTileLibrary, 0);
    /* the original pushes three words; the fourth one LoadResourcePalette
     * reads is the group (0x31) still on the stack from the call before */
    LoadResourcePalette(0, 0, 0, DISK_GROUP);
    LoadSounds();
    ClearPictureSlots();
    InstallButtonClass();
    InitHookNop();
    InitCheatCode();
    ResetCombatants();

    Unused779FA = 0;
    ClearMem((int32_t)MapIconSets, 4);
    SetMem(CombatTilesetPic, 4, 0);
    SetMem((uint8_t *)&GameVars->monster_hit_bonus, 0x400, 0);  /* all the ECL variables, from 1 */
    GameVars->difficulty = 3;
    GameVars->dungeon_area = 1;
    GameVars->current_area = 0;
    VaultSlot = 0x5a;
    GameVars->print_colour = 11;
    SetMem(&EclCode[ECL_BASE], 0x1e00, 0);
    ClearMem((int32_t)BackdropPicture, 8);
    PrevSkyGroundFrame = 0;
    SkyGroundFrame = 0;
    CreateEmptyPicture((uint8_t *)&CombatIconPic, 0x99);
    ClearMem((int32_t)Unused77A76, 0x24);
    ClearMem((int32_t)Unused77A9A, 0x20);
    for (i = 1; i <= 2; i++) {
        LoadedPictures[i].id = 0xff;
        LoadedPictures[i].picture = NULL;
    }
    SetMem(EventPicture, 6, 0);
    BigPicture = NULL;
    TreasureItems = NULL;
    SetMem(&PartyX, 6, 0);
    PartyX = 7;
    PartyY = 13;
    PartyFacing = 0;
    ClearMem((int32_t)CurrentWallSet, 4);
    GameLoaded = 1;
    CombatJustEnded = 1;
    GameJustLoaded = 0;
    RestEncounterCounter = 0;
    PartyList = NULL;
    CurrentPlayer = NULL;
    LastTradePartner = 0;
    PartyRowToRedraw = 0;
    EclPC = 0x8000;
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
    PlayerChoiceMode = 0;
    TurnIsVisible = 1;
    BigPicId = 0xff;
    MenuSelection = 1;
    GameMode = GM_EXPLORE;
    PrevGameMode = GM_PARTY_MENU;
    EffectHandlersDisabled = 0;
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
    StudyState = 0;

    /* combat icons 15-36 and 52-73 come from the COMSPR picture */
    SetPictureGroup(DISK_GROUP);
    LoadPicture((uint8_t *)NameComSpr, -1, 1, 0, (uint8_t *)&ComSprPicture);
    for (i = 15; i <= 36; i++) {
        CopyGlibEntry(ComSprPicture, i - 15, 1, CombatIconPic, i);
        CopyGlibEntry(ComSprPicture, i + 0x71, 1, CombatIconPic, i + 37);
    }
    FreePicture((uint8_t *)&ComSprPicture);

    LoadFromDisk(DISK_GROUP, (uint8_t *)NameItemsDat, 0, (uint8_t *)ReadItemTypes);
    BackdropShown = 0;
    BackdropChanged = 0;
    InitSpellHandlers();
    InstallEffectHandlers();
    InitMessageWindow();
    SetPartyOrderMoving(0);
    LoadItemData();
}

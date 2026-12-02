/* load_game_from_where.c - module m36d62 ($36D62-$370B8) of the original program.
 *
 * "Load game": the player chooses where the game comes from (a saved game
 * of this game, or a party imported from the "Secret" save disk of the
 * earlier game), then one of the slots A..J that holds a saved game.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"

/* SAS/C builtin reading a register, as <dos.h> declares it (the header
 * itself brings in the AmigaOS includes) */
extern long __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_A3  11

#define FIRST_SLOT     'A'
#define LAST_SLOT      'J'
#define SLOT_COUNT     10
#define NAME_SLOT_POS  6          /* "SavGamX": the slot letter */

/* CharacterSource */
#define SOURCE_SAVED_GAME  1
#define SOURCE_IMPORT      2

enum { FROM_POOLS, FROM_SECRET, FROM_EXIT };

extern uint8_t CharacterSource;            /* $77934 */
extern uint8_t SaveSlotLetter;             /* $77AE9 slot being loaded */
extern uint8_t GameJustLoaded;             /* $772D0 */
extern uint8_t GameMode;                   /* $75B12 */
extern char *ImportPath;                 /* $74E2C directory of the files to import */
extern uint8_t *SourceMenuText;        /* $7351A its entries: this game, secret disk, exit */
extern char *LoadFromWhereTitle;          /* $734A2 title of the first menu */
extern char *LoadWhichGameTitle;          /* $734A6 */
extern uint8_t *SaveSlotMenu;             /* $73532 entries A .. J */

extern __far char ExtParty[];            /* $37044 extension of a saved game */
extern __far char ExtSaved[];            /* $37048 extension of an imported party */
extern __far char FmtSaveName[];         /* $3704C "%s" and the slot letter */
extern __far char SaveNameBase[];        /* $37050 first part of a saved game name */
extern __far char SecretSavePath[];      /* $37057 save directory on the hard disk */
extern __far char MsgInsertSecretDisk[]; /* $3706B */
extern __far char OkExitMenu[];          /* $3708A */
extern __far char SecretSaveDiskPath[];  /* $37092 save directory on the disk */
extern __far char SaveNamePrefix[];      /* $3709B */
extern __far char MsgLoading2[];          /* $370A2 */

/*
 * LoadGameFromWhere   [$36d62]
 * Lists the saved games found (a name made of the prefix, the slot letter
 * and the extension) and loads the chosen one.  A key other than Esc in
 * the first menu goes on with the extension pointer left over from the
 * caller (the original reads a register it never set; kept, sic).
 */
static void load_game_from_where(char *extension)
{
    /* as in the original frame, the byte ScanDirNextFiltered writes (an
     * entry is a directory) is just before the flags of the slots */
    struct {
        uint8_t is_dir;
        int8_t found[SLOT_COUNT];   /* slot A.. holds a saved game */
        int16_t even;                /* puts the structure on an even address */
    } scan;
    char path[41];
    uint8_t *name;
    char *dot;
    uint8_t choice, entry, count;

    ClearTextArea(1, 1, 0x26, 0x16);
    MenuInitEntries(2);
    choice = ChooseMenu((int32_t)LoadFromWhereTitle, SourceMenuText, 0, 0);
    switch (choice) {
    case FROM_POOLS:
        CharacterSource = SOURCE_SAVED_GAME;
        extension = ExtParty;
        break;
    case FROM_SECRET:
        CharacterSource = SOURCE_IMPORT;
        extension = ExtSaved;
        break;
    case FROM_EXIT:
        return;
    default:
        if (SpecialChoiceFlag && choice == KEY_ESC)
            return;
        break;
    }

    SetMem((uint8_t *)scan.found, SLOT_COUNT, 0);
    FormatTo((int32_t)path, (int32_t)FmtSaveName, (int32_t)SaveNameBase);
    SetFileExtension((uint8_t *)path, (int32_t)extension, 1);

    if (CharacterSource == SOURCE_IMPORT) {
        ImportPath = SecretSavePath;
        if (!ScanDiskDirFirst(0, (int32_t)ImportPath, (int32_t)extension, 1, 0)) {
            MenuInitEntries(1);
            if (ChooseMenu((int32_t)MsgInsertSecretDisk, (uint8_t *)OkExitMenu, 0, 0) == 1)
                return;
            ImportPath = SecretSaveDiskPath;
            ScanDiskDirFirst(0, (int32_t)ImportPath, (int32_t)extension, 1, 0);
        }
    } else {
        if (!RequestSaveDisk())
            return;
        ScanDiskDirFirst('S', 0, (int32_t)extension, 1, 0);
    }

    /* the slots that hold a saved game */
    while ((name = (uint8_t *)ScanDirNextFiltered(&scan.is_dir)) != NULL) {
        if (IsPrefixNoCase((uint8_t *)SaveNamePrefix, name) &&
            (int8_t)name[NAME_SLOT_POS] >= FIRST_SLOT && (int8_t)name[NAME_SLOT_POS] <= LAST_SLOT)
            scan.found[(int8_t)name[NAME_SLOT_POS] - FIRST_SLOT] = 1;
    }

    /* menu entries: only those slots (two bytes per entry) */
    SetMem(MenuEntries, 0x28, 0xff);
    count = 0;
    entry = 0;
    for (SaveSlotLetter = FIRST_SLOT; (int8_t)SaveSlotLetter <= LAST_SLOT; SaveSlotLetter++) {
        if (scan.found[(int8_t)SaveSlotLetter - FIRST_SLOT]) {
            MenuEntries[(uint32_t)count * 2] = entry;
            count++;
        }
        entry++;
    }
    if (MenuEntries[0] == 0xff)
        return;                           /* no saved game */

    do {
        choice = ChooseMenu((int32_t)LoadWhichGameTitle, SaveSlotMenu, 0, 0);
        if (SpecialChoiceFlag && choice == KEY_ESC)
            SaveSlotLetter = KEY_ESC;
        else
            SaveSlotLetter = choice + FIRST_SLOT;
    } while (SaveSlotLetter != 'A' && SaveSlotLetter != 'B' && SaveSlotLetter != 'C' &&
             SaveSlotLetter != 'D' && SaveSlotLetter != 'E' && SaveSlotLetter != 'F' &&
             SaveSlotLetter != 'G' && SaveSlotLetter != 'H' && SaveSlotLetter != 'I' &&
             SaveSlotLetter != 'J' && SaveSlotLetter != KEY_ESC);
    if (SaveSlotLetter == KEY_ESC)
        return;

    /* the slot letter goes just before the extension */
    dot = (char *)FindCharPtr((uint8_t *)path, '.');
    path[dot - path - 1] = SaveSlotLetter;
    ClearStatusLine();
    PrintAt(0, 0x18, 10, 0, (int32_t)MsgLoading2);
    GameJustLoaded = 1;
    switch (CharacterSource) {
    case SOURCE_SAVED_GAME: LoadSavedGame((int32_t)path); break;
    case SOURCE_IMPORT:     LoadImportParty((int32_t)path); break;
    }
    FlushKeys();
    ClearStatusLine();
    GameMode = 0;
}

void LoadGameFromWhere(void)
{
    /* the caller's A3 is read before anything uses the register */
    load_game_from_where((char *)getreg(REG_A3));
}

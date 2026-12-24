/* load_game_from_where.c - module m36d62 ($36D62-$370B8) of the original program.
 *
 * Loading a game: the player chooses where the game comes from (a saved game
 * of this game, or a party imported from the save disk of the
 * earlier game), then one of the slots A..J that holds a saved game.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_keys.h"

#define LAST_SLOT      'J'
#define NAME_SLOT_POS  6          /* "SavGamX": the slot letter */

enum { FROM_POOLS, FROM_SECRET, FROM_EXIT };

extern char *LoadFromWhereTitle;          /* $734A2 title of the first menu */
extern char *LoadWhichGameTitle;          /* $734A6 */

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
        uint8_t is_dir;             /* ScanDirNextFiltered: a directory (not read) */
        int8_t found[SLOT_COUNT];   /* slot A.. holds a saved game */
        int16_t even;                /* puts the structure on an even address */
    } scan;
    char path[41];
    char *name;
    char *dot;
    uint8_t choice, entry, count;

    ClearTextArea(1, 1, BOX_RIGHT, 0x16);
    MenuInitEntries(2);
    choice = ChooseMenu(LoadFromWhereTitle, SourceMenuText, 0, 0);
    switch (choice) {
    case FROM_POOLS:
        CharacterSource = SOURCE_SAVE_DISK;
        extension = ExtParty;
        break;
    case FROM_SECRET:
        CharacterSource = SOURCE_IMPORT;
        extension = ExtSaved;
        break;
    case FROM_EXIT:
        return;
    default:
#ifdef POD_FIX_BUGS
        /* fixed: any other key leaves too (no source was chosen) */
        return;
#else
        if (SpecialChoiceFlag && choice == KEY_ESC)
            return;
        break;
#endif
    }

    SetMem(scan.found, SLOT_COUNT, 0);
    FormatTo(path, FmtSaveName, SaveNameBase);
    SetFileExtension(path, extension, 1);

    if (CharacterSource == SOURCE_IMPORT) {
        ImportPath = SecretSavePath;
        if (!ScanDiskDirFirst(0, ImportPath, extension, 1, 0)) {
            MenuInitEntries(1);
            if (ChooseMenu(MsgInsertSecretDisk, OkExitMenu, 0, 0) == 1)
                return;
            ImportPath = SecretSaveDiskPath;
            ScanDiskDirFirst(0, ImportPath, extension, 1, 0);
        }
    } else {
        if (!RequestSaveDisk())
            return;
        ScanDiskDirFirst('S', 0, extension, 1, 0);
    }

    /* the slots that hold a saved game */
    while ((name = ScanDirNextFiltered(&scan.is_dir)) != NULL) {
        if (IsPrefixNoCase(SaveNamePrefix, name) &&
            (int8_t)name[NAME_SLOT_POS] >= FIRST_SLOT && (int8_t)name[NAME_SLOT_POS] <= LAST_SLOT)
            scan.found[(int8_t)name[NAME_SLOT_POS] - FIRST_SLOT] = 1;
    }

    /* menu entries: only those slots (two bytes per entry) */
    SetMem(MenuEntries, sizeof(MenuEntries), 0xff);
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
        choice = ChooseMenu(LoadWhichGameTitle, SaveSlotMenu, 0, 0);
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
    dot = FindCharPtr(path, '.');
    path[dot - path - 1] = SaveSlotLetter;
    ClearStatusLine();
    PrintAt(0, STATUS_ROW, COLOUR_NORMAL, 0, MsgLoading2);
    GameJustLoaded = 1;
    switch (CharacterSource) {
    case SOURCE_SAVE_DISK: LoadSavedGame(path); break;
    case SOURCE_IMPORT:     LoadImportParty(path); break;
    }
    FlushKeys();
    ClearStatusLine();
    GameMode = GM_PARTY_MENU;
}

void LoadGameFromWhere(void)
{
    /* the caller's A3 is read before anything uses the register (host:
     * no such pointer, the extension of the saved games instead) */
    load_game_from_where((char *)GETREG_OR(REG_A3, ExtParty));
}

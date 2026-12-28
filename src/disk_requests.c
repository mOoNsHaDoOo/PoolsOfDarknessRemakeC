/* disk_requests.c - module m27030 ($27030-$273D8) of the original program.
 *
 * The display modes (freeing the pictures of the old one), the requests
 * to insert a game disk, the title lines, and the check that the save
 * disk is not write protected.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_amiga.h"

extern int16_t  DisplayMode;  /* $70E7E current display mode (DM_*) */
extern char *TitleText;  /* $7347E title of the game */
extern char *CreditsText;  /* $73482 credits line */
extern char  SaveDiskPath[];    /* $749D0 path of the save disk */

/* ChooseMenu is called here with more arguments than its prototype
 * declares (the original pushes eight; the last four are ignored) */
typedef int8_t (*ChooseMenu8Fn)(char *prompt, char *hotkeys, int16_t all_keys, int16_t pic_id,
                                int16_t unused_5, int16_t unused_6, int16_t unused_7,
                                int16_t unused_8);

extern __far char FileWriteMe[];        /* $272EC "write.me" */
extern __far char MsgWriteProtect1[];   /* $272F5 the warning, eight lines */
extern __far char MsgWriteProtect2[];   /* $2730E */
extern __far char MsgWriteProtect3[];   /* $27329 */
extern __far char MsgWriteProtect4[];   /* $2733E */
extern __far char MsgWriteProtect5[];   /* $27358 */
extern __far char MsgWriteProtect6[];   /* $27372 */
extern __far char MsgWriteProtect7[];   /* $2738B */
extern __far char MsgWriteProtect8[];   /* $273A4 */
extern __far char MsgContinueAnyway[];  /* $273B7 */
extern __far char MenuYesNo[];          /* $273D1 */

#define ID_VALIDATED    82      /* InfoData.id_DiskState: disk writable */

/* the game disks are named A, B, C; messages call them 1, 2, 3 */
static int8_t disk_number(int8_t disk)
{
    if (disk == 'A')
        disk = '1';
    else if (disk == 'B')
        disk = '2';
    else if (disk == 'C')
        disk = '3';
    return disk;
}

/*
 * DisplayHookNop   [$27030]
 * Empty hook; nothing in the C sources calls it.
 * Never called by the game (docs/UNUSED.md).
 */
void DisplayHookNop(void)
{
}

/*
 * IconHookNop   [$27032]
 * Empty hook called at the end of LoadCharacterIcon.
 */
void IconHookNop(void)
{
}

/*
 * SwitchDisplayMode   [$27034]
 * Frees what the old display mode kept in memory.
 */
void SwitchDisplayMode(int16_t mode)
{
    if (mode == DisplayMode)
        return;
    switch (DisplayMode) {
    case DM_MAP:
        UnloadPicFile();
        FreeMapIconSets();
        FreeBackdrop();
        break;
    case DM_PICTURE:
        UnloadPicFile();
        break;
    case DM_BIG_PICTURE:
        FreeBigPic();
        break;
    }
    DisplayMode = mode;
}

/*
 * ShowDiskRequest   [$27090]
 * Clears the status line and, when show is set, prints the request with
 * the number of the disk.
 */
void ShowDiskRequest(int16_t show, int16_t disk, char *format)
{
    char text[39];

    ClearStatusLine();
    if ((uint8_t)show) {
        FormatTo(text, format, (int16_t)disk_number((int8_t)disk));
        PrintAt(0, STATUS_ROW, COLOUR_NORMAL, BACKGROUND_LOW, text);
    }
    UpdateScreen();
}

/*
 * InsertDiskMessage   [$270fa]
 * Disk prompt hook (SetDiskPromptHook) used at the start of the game:
 * prints the request (format with the number of the disk) in the message
 * window in colour 15, without waiting.  The first argument is ignored.
 */
void InsertDiskMessage(int16_t unused, int16_t disk, char *format)
{
    int8_t number = disk_number((int8_t)disk);

    SetMessageColour(COLOUR_WHITE);
    PrintMessageNoWait(format, (int16_t)number);
}

/*
 * PrintTitleCredits   [$2713c]
 * Prints the title of the game and the credits line on text rows 5 and 6.
 */
void PrintTitleCredits(void)
{
    PrintAt(0x0b, 5, COLOUR_NORMAL, 0, TitleText);
    PrintAt(4, 6, COLOUR_NORMAL, 0, CreditsText);
}

/*
 * StoreSaveDiskPath   [$2716e]
 * Called by LoadFromDisk with the path where "write.me" was found.
 */
int32_t StoreSaveDiskPath(int16_t unused, char *path)
{
    strcpy(SaveDiskPath, path);
    return 1;
}

/*
 * CheckSaveDisk   [$27180]
 * Finds the save disk (where "write.me" is) and warns when it is write
 * protected: the player may quit.  The last argument of ChooseMenu is the
 * value the caller left in register D5 (sic: never set here).
 */
void CheckSaveDisk(void)
{
    int16_t caller_d5 = (int16_t)__builtin_getreg(REG_D5);
    char buffer[39];            /* room for an aligned DiskInfoData */
    struct DiskInfoData *info;
    int32_t lock;
    int8_t protected;
    int8_t key;

    LoadFromDisk(DISK_SAVE, FileWriteMe, FILE_READ, FUNCTION_AS(FileCallback, StoreSaveDiskPath));
    protected = 1;
    lock = Lock(SaveDiskPath, ACCESS_READ);
    if (lock != 0) {
        /* Info wants a longword aligned block */
        info = (struct DiskInfoData *)(((uintptr_t)buffer + 3) & ~(uintptr_t)3);
        if (Info(lock, info) != 0 && info->disk_state == ID_VALIDATED)
            protected = 0;
        UnLock(lock);
    }
    if (!protected)
        return;

    SetDrawMode(1);
    DrawPlainFrame();
    PrintAt(6, 4, COLOUR_WHITE, 0, MsgWriteProtect1);
    PrintAt(6, 6, COLOUR_WHITE, 0, MsgWriteProtect2);
    PrintAt(6, 8, COLOUR_WHITE, 0, MsgWriteProtect3);
    PrintAt(6, 10, COLOUR_WHITE, 0, MsgWriteProtect4);
    PrintAt(6, 12, COLOUR_WHITE, 0, MsgWriteProtect5);
    PrintAt(6, 14, COLOUR_WHITE, 0, MsgWriteProtect6);
    PrintAt(6, 16, COLOUR_WHITE, 0, MsgWriteProtect7);
    PrintAt(6, 18, COLOUR_WHITE, 0, MsgWriteProtect8);
    SetDrawMode(0);
    UpdateScreen();
    key = FUNCTION_AS(ChooseMenu8Fn, ChooseMenu)(MsgContinueAnyway, MenuYesNo,
                                                 10, 10, 15, 0, 0, (int8_t)caller_d5);
    if (key == 'N')
        QuitGame();
}

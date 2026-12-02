/* disk_requests.c - module m27030 ($27030-$273D8) of the original program.
 *
 * The display modes (freeing the pictures of the old one), the requests
 * to insert a game disk, the title lines, and the check that the save
 * disk is not write protected.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DisplayMode;  /* $70E7E current display mode (DM_*) */
extern char *TitleText;  /* $7347E title of the game */
extern char *CreditsText;  /* $73482 credits line */
extern char  SaveDiskPath[];    /* $749D0 path of the save disk */

/* the builtin of SAS/C that reads a register (dos.h: getreg) */
extern long __builtin_getreg(int);
#define REG_D5  5

/* ChooseMenu is called here with more arguments than its prototype
 * declares (the original pushes eight) */
typedef int8_t (*ChooseMenu8Fn)(int32_t prompt, uint8_t *choices, int16_t x, int16_t y, int16_t colour,
                              int16_t a, int16_t b, int16_t c);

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

/* display modes and what they keep in memory */
#define DM_MAP          0       /* area: picture, map icons, backdrop */
#define DM_PICTURE      2
#define DM_BIG_PICTURE  3

#define GROUP_SAVE_DISK 0x53
#define ACCESS_READ     (-2)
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
 */
void DisplayHookNop(void)
{
}

/*
 * IconHookNop   [$27032]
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
void ShowDiskRequest(int16_t show, int16_t disk, int32_t format)
{
    char text[39];

    ClearStatusLine();
    if ((uint8_t)show) {
        FormatTo((int32_t)text, format, (int16_t)disk_number((int8_t)disk));
        PrintAt(0, 0x18, 10, 6, (int32_t)text);
    }
    UpdateScreen();
}

/*
 * InsertDiskMessage   [$270fa]
 */
void InsertDiskMessage(int16_t unused, int16_t disk, int32_t format)
{
    int8_t number = disk_number((int8_t)disk);

    SetMessageColour(15);
    PrintMessageNoWait(format, (int16_t)number);
}

/*
 * PrintTitleCredits   [$2713c]
 */
void PrintTitleCredits(void)
{
    PrintAt(0x0b, 5, 10, 0, (int32_t)TitleText);
    PrintAt(4, 6, 10, 0, (int32_t)CreditsText);
}

/*
 * StoreSaveDiskPath   [$2716e]
 * Called by LoadFromDisk with the path where "write.me" was found.
 */
int32_t StoreSaveDiskPath(int16_t unused, int32_t path)
{
    strcpy(SaveDiskPath, (char *)path);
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
    int16_t d5 = (int16_t)__builtin_getreg(REG_D5);
    char buffer[39];            /* room for an aligned DiskInfoData */
    struct DiskInfoData *info;
    int32_t lock;
    int8_t protected;
    int8_t key;

    LoadFromDisk(GROUP_SAVE_DISK, (uint8_t *)FileWriteMe, 0, (uint8_t *)StoreSaveDiskPath);
    protected = 1;
    lock = Lock((int32_t)SaveDiskPath, ACCESS_READ);
    if (lock != 0) {
        /* Info wants a longword aligned block */
        info = (struct DiskInfoData *)(((uint32_t)buffer + 3) & ~3UL);
        if (Info(lock, (int32_t)info) != 0 && info->disk_state == ID_VALIDATED)
            protected = 0;
        UnLock(lock);
    }
    if (!protected)
        return;

    SetDrawMode(1);
    DrawPlainFrame();
    PrintAt(6, 4, 15, 0, (int32_t)MsgWriteProtect1);
    PrintAt(6, 6, 15, 0, (int32_t)MsgWriteProtect2);
    PrintAt(6, 8, 15, 0, (int32_t)MsgWriteProtect3);
    PrintAt(6, 10, 15, 0, (int32_t)MsgWriteProtect4);
    PrintAt(6, 12, 15, 0, (int32_t)MsgWriteProtect5);
    PrintAt(6, 14, 15, 0, (int32_t)MsgWriteProtect6);
    PrintAt(6, 16, 15, 0, (int32_t)MsgWriteProtect7);
    PrintAt(6, 18, 15, 0, (int32_t)MsgWriteProtect8);
    SetDrawMode(0);
    UpdateScreen();
    key = ((ChooseMenu8Fn)ChooseMenu)((int32_t)MsgContinueAnyway, (uint8_t *)MenuYesNo,
                                      10, 10, 15, 0, 0, (int8_t)d5);
    if (key == 'N')
        QuitGame();
}

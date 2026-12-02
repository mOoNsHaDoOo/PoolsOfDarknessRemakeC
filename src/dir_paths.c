/* dir_paths.c - module m56aee ($56AEE-$56EB6) of the original program.
 *
 * Output to the printer, the directory scan used by the load and save
 * requesters (one FileInfoBlock shared by all the scans), and the walk
 * through the AmigaDOS device list to tell whether a disk is in a drive
 * and to build the full path of the current directory.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

/* objects of the DATA hunk */
extern int32_t PrinterHandle;              /* $75702 file handle of PRT: */
extern uint16_t PrinterReady;              /* $75700 the last character got out */
extern int32_t DirLock;                    /* $73E52 lock of the directory being scanned */
extern struct PodFileInfoBlock *DirFileInfo;  /* $755F4 (longword aligned in DirFibBuffer) */
extern uint8_t DirFibBuffer[];          /* $755F8 room for the FileInfoBlock */

/* strings in the code hunk */
extern __far char StrSysAssign[];       /* $56EA0 name of the SYS: assign */
extern __far char StrColon[];           /* $56EA4 */
extern __far char MsgExamineFailed[];   /* $56EA6 debug message */

/* AmigaDOS: BCPL pointers and the device list */
#define BADDR(bptr)       ((void *)((uint32_t)(bptr) << 2))
#define ACCESS_READ       -2

#define DLT_DEVICE        0
#define DLT_DIRECTORY     1             /* an assign */
#define DLT_VOLUME        2

#define DL_NAME(entry)    (((struct PodBString *)BADDR((entry)->name))->text)

#define PATH_SIZE         0x4f          /* room of the path buffer */

/* first entry of the AmigaDOS device list */
static struct PodDosListEntry *FirstDosEntry(void)
{
    struct PodRootNode *root = ((struct PodDosLibrary *)DOSBase)->root;
    struct PodDosInfo *info = BADDR(root->info);

    return BADDR(info->dev_info);
}

/*
 * ClosePrinter   [$56aee]
 */
void ClosePrinter(void)
{
    Close(PrinterHandle);
    ShowFrontScreen();
}

/*
 * PrinterPutChar   [$56afe]
 * Sends one character (the low byte of the argument) to the printer; on failure brings the game screen back.
 */
void PrinterPutChar(int16_t ch)
{
    uint8_t c = (uint8_t)ch;

    if (Write(PrinterHandle, (int32_t)&c, 1) == 1) {
        PrinterReady = 1;
    } else {
        PrinterReady = 0;
        ShowFrontScreen();
    }
}

/*
 * PrinterOk   [$56b2e]
 */
int16_t PrinterOk(void)
{
    return (int8_t)PrinterReady;
}

/*
 * IsVolumeMounted   [$56b36]
 * device: a device name such as "DF0" (turned to upper case in place).
 * -1 no such device, 0 the drive is empty, 1 a disk is in it (a volume
 * served by the same handler task).
 */
int16_t IsVolumeMounted(char *device)
{
    char *p;
    struct PodDosListEntry *first, *dev, *vol;
    int32_t task;

    for (p = device; *p != '\0'; p++)
        *p = ToUpperCase(*p);
    first = FirstDosEntry();
    for (dev = first; dev != NULL; dev = BADDR(dev->next)) {
        if (dev->type == DLT_DEVICE && IsPrefixNoCase(device, DL_NAME(dev))) {
            task = dev->task;
            for (vol = first; vol != NULL; vol = BADDR(vol->next)) {
                if (vol->type == DLT_VOLUME && vol->task == task)
                    return 1;
            }
            return 0;
        }
    }
    return -1;
}

/*
 * ScanDirFirst   [$56bd4]
 * Starts the scan of a directory.  A path starting with a three letter
 * device ("DF1:...") is only tried when a disk is in that drive.
 * 0 ok, -1 not found.
 */
int16_t ScanDirFirst(char *path)
{
    char device[80];

    strcpy(device, path);
    if (device[3] == ':') {
        device[3] = '\0';
        if (IsVolumeMounted(device) <= 0)
            return -1;
    }
    DirFileInfo = (struct PodFileInfoBlock *)(((uint32_t)DirFibBuffer + 3) & ~3L);
    if (DirLock != 0) {
        UnLock(DirLock);
        DirLock = 0;
    }
    DirLock = Lock((int32_t)path, ACCESS_READ);
    if (DirLock != 0) {
        if (Examine(DirLock, (int32_t)DirFileInfo))
            return 0;
        UnLock(DirLock);
        DirLock = 0;
    }
    return -1;
}

/*
 * ScanDirNext   [$56c70]
 * Name of the next entry of the directory, 0 at the end (the lock is
 * released).
 */
int32_t ScanDirNext(void)
{
    if (DirLock == 0)
        return 0;
    if (ExNext(DirLock, (int32_t)DirFileInfo))
        return (int32_t)DirFileInfo->file_name;
    UnLock(DirLock);
    DirLock = 0;
    return 0;
}

/*
 * DirEntryIsDir   [$56ca6]
 * $FF if the entry just read is a directory, 0 if it is a file.
 */
int16_t DirEntryIsDir(void)
{
    if (DirFileInfo->entry_type < 0)
        return 0;
    return 0xff;
}

/*
 * VolumeDeviceName   [$56cba]
 * Finds the entry of the device list with this name and type (a volume or
 * an assign) and returns the name of the device it is in (0 if none).
 * When no device matches, the original goes on with the outer scan from
 * the null pointer the inner loop left behind (sic: it reads address 0).
 */
int32_t VolumeDeviceName(char *name, int16_t type)
{
    struct PodDosListEntry *first, *entry;
    int32_t task;

    first = FirstDosEntry();
    for (entry = first; entry != NULL; entry = BADDR(entry->next)) {
        if (type == entry->type && (int8_t)StringsEqualNoCase(name, DL_NAME(entry))) {
            task = entry->task;
            for (entry = first; entry != NULL; entry = BADDR(entry->next)) {
                if (entry->type == DLT_DEVICE && entry->task == task)
                    return (int32_t)DL_NAME(entry);
            }
        }
    }
    return 0;
}

/*
 * GetCurrentDirPath   [$56d46]
 * Full path of the current directory ("DF0:dir/sub"), built from the
 * current directory up to the root, each name put in front of the others
 * (at most PATH_SIZE - 1 characters).  Without a current directory: the
 * device of the SYS: assign.
 * ParentDir is declared as returning a word in the original, so the lock
 * is cut to 16 bits and sign extended (sic).
 */
void GetCurrentDirPath(char *path)
{
    struct PodProcess *task;
    char *name;
    int32_t lock, parent;
    int16_t len;

    DirFileInfo = (struct PodFileInfoBlock *)((uint32_t)DirFibBuffer & ~3L);
    *path = '\0';
    task = (struct PodProcess *)FindTask(0);
    if (task->current_dir == 0) {
        name = (char *)VolumeDeviceName(StrSysAssign, DLT_DIRECTORY);
        len = strlen(name);
        MoveMem(name, path, len);
        MoveMem(StrColon, path + len, 2);
        return;
    }
    for (lock = task->current_dir; lock != 0; lock = parent) {
        if (!Examine(lock, (int32_t)DirFileInfo))
            ConsolePrintf((int32_t)MsgExamineFailed);
        parent = (int16_t)ParentDir(lock);
        if (parent == 0) {
            /* the root: the name of the volume becomes "device:" */
            name = (char *)VolumeDeviceName(DirFileInfo->file_name, DLT_VOLUME);
            len = MinWord(PATH_SIZE, strlen(name) + 1);
            MoveMem(path, path + len, PATH_SIZE - len);
            MoveMem(name, path, len);
            path[len - 1] = ':';
        } else {
            len = MinWord(PATH_SIZE, strlen(DirFileInfo->file_name) + 1);
            MoveMem(path, path + len, PATH_SIZE - len);
            MoveMem(DirFileInfo->file_name, path, len);
            if (lock != task->current_dir)
                path[len - 1] = '/';
        }
        path[PATH_SIZE - 1] = '\0';
        if (lock != task->current_dir)
            UnLock(lock);
    }
}

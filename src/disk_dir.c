/* disk_dir.c - module m4fb90 ($4FB90-$4FE22) of the original program.
 *
 * Settings of the disks (message hook, volume names, letter of the save
 * disk), the directory scan of a disk of the game (saved games and
 * characters), the tile library and the decode buffer.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

#define DIR_ATTR         0x10           /* DirEntryIsDir: a directory */
#define TILE_GROUP_ROWS  8

/* disk settings */
extern char    *DiskPromptArg;                 /* $73884 name of the game disk: set, never read
                                                  here */

/* directory scan */
extern char *ScanDirPattern;              /* $75098 extension wanted (NULL: any) */
extern uint8_t ScanWantFiles;             /* $7509C */
extern uint8_t ScanWantDirs;              /* $7509D */

/* decode buffer */
extern int32_t  DBBufferSize;                 /* $752A6 */

extern __far char TextAllFiles[];       /* $4FCE4 "*.*" */
extern __far char TextDriveDF1b[];      /* $4FCE8 */
extern __far char TileLibraryExt[];     /* $4FDD8 */
extern __far char MsgNoMemoryDBInit[];  /* $4FE0A */

/*
 * SetDiskPromptHook   [$4fb90]
 * Sets the routine that asks for a disk (hook(kind, disk, text); NULL: no
 * requests), whether the disks are found by volume name, the name of the
 * game disk (DiskPromptArg, never read) and the letter of the save disk.
 */
void SetDiskPromptHook(void (*hook)(int16_t kind, int16_t disk, char *text), int16_t use_volumes,
                       char *disk_name, int16_t save_disk)
{
    DiskPromptHook = hook;
    UseDiskVolumes = (uint8_t)use_volumes;
    DiskPromptArg = disk_name;
    SaveDiskLetter = (uint8_t)save_disk;
}

/*
 * ScanDiskDirFirst   [$4fbaa]
 * Starts the scan of the directory of a disk of the game (disk 0: of
 * 'path'), trying the drives as TryLoadFile does.  ScanDirNextFiltered
 * then returns the files with extension 'extension' and/or the
 * directories.  Returns 1 when the directory was found.
 */
int8_t ScanDiskDirFirst(int16_t disk, char *path, char *extension, int16_t want_files,
                        int16_t want_dirs)
{
    int8_t d = (int8_t)disk;
    int8_t dirs = (int8_t)want_dirs;
    int16_t slot, tries;
    char dir[FILE_NAME_SIZE];

    ScanDirPattern = extension;
    ScanWantDirs = dirs;
    ScanWantFiles = (uint8_t)want_files;
    if (d == DISK_SAVE)
        slot = SAVE_DISK_SLOT;
    else if (IsUpperCase(d))
        slot = d - 'A';
    else if (IsDigitChar(d))
        slot = d - '0';
    else
        slot = 0;

    for (tries = 3; --tries >= 0; ) {
        if (d != 0) {
            /* the path of "*.*" on the disk, without the "*.*" */
            BuildDiskPath(dir, d, DriveOfDisk[slot], TextAllFiles);
            dir[(int16_t)strlen(dir) - 4] = 0;
        } else {
            strcpy(dir, path);
        }
        /* the original also passes DIR_ATTR (0 without directories),
         * which ScanDirFirst does not read */
        if (ScanDirFirst(dir) >= 0)
            return 1;
        if (d == 0)
            return 0;
        if (++DriveOfDisk[slot] > MAX_DRIVE) {
            DriveOfDisk[slot] = 0;
        } else if (DriveOfDisk[slot] == 2 && IsVolumeMounted(TextDriveDF1b) < 1) {
            DriveOfDisk[slot] = 0;
            tries--;
        }
    }
    return 0;
}

/*
 * ScanDirNextFiltered   [$4fcec]
 * The next entry of the scan, of the kinds wanted ("." and ".." left
 * out, files filtered by extension); *is_dir tells which.  Returns the
 * name, or NULL at the end.
 */
char *ScanDirNextFiltered(uint8_t *is_dir)
{
    char *name;
    int16_t dir;
    char ext[FILE_NAME_SIZE];

    for (;;) {
        name = ScanDirNext();
        if (name == NULL)
            return NULL;
        dir = DirEntryIsDir() & DIR_ATTR;
        if (dir != 0 && !ScanWantDirs)
            continue;
        if (dir == 0 && !ScanWantFiles)
            continue;
        if (dir != 0) {
            if (name[0] == '.' && (name[1] == 0 || (name[1] == '.' && name[2] == 0)))
                continue;
            break;
        }
        if (ScanDirPattern == NULL)
            break;
        ExtensionOf(name, ext);
        if (StringsEqualNoCase(ScanDirPattern, ext))
            break;
    }
    *is_dir = (dir != 0) ? 1 : 0;
    return name;
}

/*
 * InitTileLibrary   [$4fd7e]
 * The tile libraries have their masks inverted when loaded.
 */
void InitTileLibrary(void)
{
    RegisterLibSignature(TILE_MAGIC, InvertTileMaskCb);
    SetTileGroup(TILE_GROUP_ROWS);
}

/*
 * CloseTileLibrary   [$4fd9a]
 * Empty: the counterpart of InitTileLibrary (just before it), called
 * first by ShutdownSystem as InitTileLibrary is called last by InitSystem.
 */
void CloseTileLibrary(void)
{
}

/*
 * LoadTileLibrary   [$4fd9c]
 * Loads 'name' (extension .TLB) into resource group 'group'.
 */
void LoadTileLibrary(int16_t disk, char *name, int16_t group)
{
    char path[FILE_NAME_SIZE];

    strcpy(path, name);
    SetFileExtension(path, TileLibraryExt, 1);
    LoadGlibFile((int8_t)disk, path, group);
}

/*
 * AllocDBBuffer   [$4fddc]
 * The buffer of the text decode tables (TextHuffmanTable).
 */
void AllocDBBuffer(int32_t size)
{
    DBBuffer = AllocBlock(size);
    if (DBBuffer == NULL)
        ShowError(MsgNoMemoryDBInit);
    DBBufferSize = size;
}

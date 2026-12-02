/* build_disk_path.c - module m4f784 ($4F784-$4F84C) of the original
 * program.
 *
 * The path of a file on a disk of the game: the drive the disk was last
 * found in (DF0:, DF1:, ...) or, when the disks have volume names, the
 * volume ("SAVE", "DISKA", "DISKB", ...).
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"

#define DISK_SAVE        'S'

extern uint8_t UseDiskVolumes;                 /* $73882 the disks have volume names */

extern __far char TextDriveDF0[];       /* $4F83C */
extern __far char TextSaveVolume[];     /* $4F841 */
extern __far char TextDiskVolume[];     /* $4F846 the last letter is replaced */

/*
 * ReadFileToEnd   [$4f784]
 * TryLoadFile callback: reads the whole file (makes the drive spin after
 * a write).
 */
int32_t ReadFileToEnd(int16_t file)
{
    uint8_t buffer[512];

    while (FileRead(file, (int32_t)buffer, sizeof(buffer)) > 0)
        ;
    return 1;
}

/*
 * BuildDiskPath   [$4f7b0]
 * path = drive (1: DF0:, 2: DF1:, 0: none) + volume of the disk + name;
 * disk 0: the name as it is.
 */
void BuildDiskPath(uint8_t *path, int16_t disk, int16_t drive, uint8_t *name)
{
    int8_t d = (int8_t)disk;

    if (d == 0) {
        strcpy((char *)path, (char *)name);
        return;
    }
    path[0] = 0;
    if (drive != 0) {
        strcpy((char *)path, TextDriveDF0);
        path[2] = (int8_t)path[2] + drive - 1;
    }
    if (UseDiskVolumes) {
        if (d == DISK_SAVE) {
            StrCat((int32_t)path, (int32_t)TextSaveVolume);
        } else if (d > ' ') {
            StrCat((int32_t)path, (int32_t)TextDiskVolume);
            path[(int16_t)strlen((char *)path) - 1] = d;
        }
    }
    AppendPathPart(path, (int32_t)name);
}

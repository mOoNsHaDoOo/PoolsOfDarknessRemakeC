/* try_load_file.c - module m4f84c ($4F84C-$4FA6A) of the original program.
 *
 * Opening a file on a disk of the game.  Each disk remembers the drive it
 * was last found in (DriveOfDisk); when the file is not there the next
 * drive is tried (DF0:, DF1: if mounted, then no drive).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define DISK_SAVE        'S'
#define DISK_FIXED_DRIVE 0x80   /* disk letter: do not try other drives */
#define SAVE_DISK_SLOT   4
#define MAX_DRIVE        2

extern int16_t DriveOfDisk[];                /* $7388A drive of each disk (0 none, 1 DF0:, 2 DF1:) */

extern __far char SpinDiskFile[];       /* $4FA60 */
extern __far char TextDriveDF1[];       /* $4FA69 */

/*
 * TryLoadFile   [$4f84c]
 * Opens 'name' on disk 'disk' (a letter, 'S' the save disk, a digit, or 0
 * for a plain path; lower case or bit 7: only the drive remembered) and
 * passes it to the callback (int8_t callback(int16_t file, uint8_t *path), non
 * zero when done).  A read or write error is shown and retried; a missing
 * file moves on to the next drive, three tries in all.  After a write the
 * save disk is read once.  Returns 1 when done.
 */
int8_t TryLoadFile(int16_t disk, int32_t name, int16_t mode, uint8_t *callback)
{
    int8_t (*done)(int16_t file, uint8_t *path) = (int8_t (*)(int16_t, uint8_t *))callback;
    uint8_t d = (uint8_t)disk;
    int8_t fixed;
    int16_t slot, tries, file;
    char path[79];

    if (d & DISK_FIXED_DRIVE) {
        fixed = 1;
        d &= 0x7f;
    } else if (IsLowerCase((int8_t)d)) {
        fixed = 1;
        d = (uint8_t)ToUpperCase((int8_t)d);
    } else {
        fixed = 0;
    }
    if (d == DISK_SAVE)
        slot = SAVE_DISK_SLOT;
    else if (IsUpperCase((int8_t)d))
        slot = (int8_t)d - 'A';
    else if (IsDigitChar((int8_t)d))
        slot = (int8_t)d - '0';
    else
        slot = 0;

    for (tries = 3; --tries >= 0; ) {
        BuildDiskPath((uint8_t *)path, (int8_t)d, d != 0 ? DriveOfDisk[slot] : 0, (uint8_t *)name);
        /* the original also passes the mode (0 for FILE_DELETE) to the
         * open functions, which do not read it */
        if (mode == FILE_CREATE || (file = FileOpenNew((int32_t)path)) >= 0) {
            if (mode == FILE_REWRITE) {
                FileClose(file);
                file = FileOpenOld((int32_t)path);
            } else if (mode == FILE_CREATE) {
                file = FileOpenOld((int32_t)path);
            }
            if (file >= 0 && (done == NULL || done(file, (uint8_t *)path))) {
                FileClose(file);
                if (mode == FILE_DELETE)
                    FileDelete((int32_t)path);
                if (mode != FILE_READ)
                    LoadFromDisk(DISK_SAVE, (uint8_t *)SpinDiskFile, FILE_READ, (uint8_t *)ReadFileToEnd);
                ShowFrontScreen();
                return 1;
            }
            if (file >= 0)
                FileClose(file);
            /* read or write error */
            AskForDisk(2, mode != FILE_READ, 0);
            Beep();
            WaitForInput();
            AskForDisk(0, 0, 0);
        }
        if (d == 0 || fixed)
            return 0;
        /* the next drive */
        if (++DriveOfDisk[slot] > MAX_DRIVE) {
            DriveOfDisk[slot] = 0;
        } else if (DriveOfDisk[slot] == 2 && IsVolumeMounted((int32_t)TextDriveDF1) < 1) {
            DriveOfDisk[slot] = 0;
            tries--;
        }
    }
    return 0;
}

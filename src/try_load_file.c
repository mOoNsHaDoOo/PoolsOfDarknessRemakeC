/* try_load_file.c - module m4f84c ($4F84C-$4FA6A) of the original program.
 *
 * Opening a file on a disk of the game.  Each disk remembers the drive it
 * was last found in (DriveOfDisk); when the file is not there the next
 * drive is tried (DF0:, DF1: if mounted, then no drive).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define DISK_FIXED_DRIVE 0x80   /* disk letter: do not try other drives */


extern __far char SpinDiskFile[];       /* $4FA60 */
extern __far char TextDriveDF1[];       /* $4FA69 */

/*
 * TryLoadFile   [$4f84c]
 * Opens 'name' on disk 'disk' (a letter, 'S' the save disk, a digit, or 0
 * for a plain path; lower case or bit 7: only the drive remembered) and
 * passes it to the callback (non zero when done).  A read or write error
 * is shown and retried; a missing file moves on to the next drive, three
 * tries in all (DF1: not mounted costs one of them).  After any mode but
 * FILE_READ (a write, a deletion) a file of the save disk is read once.
 * Returns 1 when done.
 */
int8_t TryLoadFile(int16_t disk, char *name, int16_t mode, FileCallback callback)
{
    uint8_t disk_char = (uint8_t)disk;
    int8_t fixed;
    int16_t slot, tries, file;
    char path[FILE_NAME_SIZE];

    if (disk_char & DISK_FIXED_DRIVE) {
        fixed = 1;
        disk_char &= (uint8_t)~DISK_FIXED_DRIVE;
    } else if (IsLowerCase((int8_t)disk_char)) {
        fixed = 1;
        disk_char = (uint8_t)ToUpperCase((int8_t)disk_char);
    } else {
        fixed = 0;
    }
    if (disk_char == DISK_SAVE)
        slot = SAVE_DISK_SLOT;
    else if (IsUpperCase((int8_t)disk_char))
        slot = (int8_t)disk_char - 'A';
    else if (IsDigitChar((int8_t)disk_char))
        slot = (int8_t)disk_char - '0';
    else
        slot = 0;

    for (tries = 3; --tries >= 0; ) {
        BuildDiskPath(path, (int8_t)disk_char, disk_char != 0 ? DriveOfDisk[slot] : 0, name);
        /* the original also passes the mode (0 for FILE_DELETE) to the
         * open functions, which do not read it */
        if (mode == FILE_CREATE || (file = FileOpenExisting(path)) >= 0) {
            if (mode == FILE_REWRITE) {
                FileClose(file);
                file = FileCreate(path);
            } else if (mode == FILE_CREATE) {
                file = FileCreate(path);
            }
            if (file >= 0 && (callback == NULL || callback(file, path))) {
                FileClose(file);
                if (mode == FILE_DELETE)
                    FileDelete(path);
                if (mode != FILE_READ)
                    LoadFromDisk(DISK_SAVE, SpinDiskFile, FILE_READ,
                                 FUNCTION_AS(FileCallback, ReadFileToEnd));
                ShowFrontScreen();
                return 1;
            }
            if (file >= 0)
                FileClose(file);
            /* read or write error */
            AskForDisk(DISK_PROMPT_ERROR, mode != FILE_READ, 0);
            Beep();
            WaitForInput();
            AskForDisk(DISK_PROMPT_RESTORE, 0, 0);
        }
        if (disk_char == 0 || fixed)
            return 0;
        /* the next drive */
        if (++DriveOfDisk[slot] > MAX_DRIVE) {
            DriveOfDisk[slot] = 0;
        } else if (DriveOfDisk[slot] == 2 && IsVolumeMounted(TextDriveDF1) < 1) {
            DriveOfDisk[slot] = 0;
            tries--;
        }
    }
    return 0;
}

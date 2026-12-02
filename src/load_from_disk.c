/* load_from_disk.c - module m4fa6e ($4FA6E-$4FB90) of the original program.
 *
 * Opening a file on a disk of the game, asking the player to insert the
 * disk until it is found.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define DISK_SAVE        'S'
#define SAVE_DISK_SLOT   4
#define KEY_QUIT         'Q'
#define KEY_CANCEL       'C'
#define KEY_WHICH_FILE   '?'

extern int16_t DriveOfDisk[];                /* $7388A drive of each disk */

extern __far char FmtOnFile[];          /* $4FB88 */

/*
 * LoadFromDisk   [$4fa6e]
 * TryLoadFile until it succeeds; after each failure "Insert disk ..." and
 * a key: Q quits the game, C gives up, ? shows the file name.  A disk
 * never found in a drive is looked for in DF0: next time.
 */
void LoadFromDisk(int16_t disk, uint8_t *name, int16_t mode, uint8_t *callback)
{
    int8_t d = (int8_t)disk;
    int16_t key, slot;

    while (!TryLoadFile(d, (int32_t)name, mode, callback)) {
        AskForDisk(1, d, (int32_t)name);
        Beep();
        FlushInput();
        while (!InputPending())
            UpdateMusic();
        key = 0;
        if (KeyPressed())
            key = GetKey();
        else
            FlushInput();
        AskForDisk(0, 0, 0);
        if (key == KEY_QUIT) {
            ShutdownSystem();
            RunExitHandlers(1);
        } else if (key == KEY_CANCEL) {
            return;
        } else if (key == KEY_WHICH_FILE) {
            ShowError((int32_t)FmtOnFile, name);
        }
        if (d == DISK_SAVE)
            slot = SAVE_DISK_SLOT;
        else if (IsUpperCase(d))
            slot = d - 'A';
        else if (IsDigitChar(d))
            slot = d - '0';
        else
            slot = 0;
        if (d != 0 && DriveOfDisk[slot] == 0)
            DriveOfDisk[slot]++;
    }
}

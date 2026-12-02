/* retry_file_access.c - module m351ea ($351EA-$35270) of the original program.
 *
 * Writing a file (a saved game, a character) with a "Try again / Exit"
 * menu when the disk access fails.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_game.h"


/* messages of this module (code hunk) */
extern __far char MsgSaveError[];        /* $35254 */
extern __far char TryAgainMenuText[];    /* $35260 */

#define DISK_SAVE        'S'    /* disk of the saved games */
#define ACCESS_WRITE     4      /* TryLoadFile: write the file with the handler */
#define ENTRY_EXIT       1

/*
 * RetryFileAccess   [$351ea]
 * The result of TryLoadFile, or 1 when the player gives up.
 */
int8_t RetryFileAccess(uint8_t *file_name, uint8_t *handler)
{
    int8_t ok;

    MenuInitEntries(1);
    for (;;) {
        ok = TryLoadFile(DISK_SAVE, (int32_t)file_name, ACCESS_WRITE, handler);
        if (ok)
            return ok;
        if (ChooseMenu((int32_t)MsgSaveError, (uint8_t *)TryAgainMenuText, 0,
                       GameMode == GM_CAMP) == ENTRY_EXIT)
            return 1;
        MenuInitEntries(1);
    }
}

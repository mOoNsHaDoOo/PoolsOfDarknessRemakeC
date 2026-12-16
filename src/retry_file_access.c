/* retry_file_access.c - module m351ea ($351EA-$35270) of the original program.
 *
 * Writing a file (a saved game, a character) with a retry or exit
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

/*
 * RetryFileAccess   [$351ea]
 * Creates the file on the save disk with the handler, offering the
 * retry/exit menu after each failure.  Returns the result of TryLoadFile
 * once it succeeds, or 1 when the player gives up: the same value as a
 * success, so a caller cannot tell the two apart.
 */
int8_t RetryFileAccess(char *file_name, FileCallback handler)
{
    int8_t ok;

    MenuInitEntries(1);
    for (;;) {
        ok = TryLoadFile(DISK_SAVE, file_name, FILE_CREATE, handler);
        if (ok)
            return ok;
        if (ChooseMenu(MsgSaveError, TryAgainMenuText, 0,
                       GameMode == GM_CAMP) == ENTRY_EXIT)
            return 1;
        MenuInitEntries(1);
    }
}

/* list_character_files.c - module m35516 ($35516-$355C2) of the original program.
 *
 * The characters that can be loaded (or deleted): the save disk is asked
 * for, then the character files are listed ("pc" files of this game, or
 * "who" files to import).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char PatternPc[];           /* $3558A */
extern __far char PatternWho[];          /* $3558D */
extern __far char MsgNoneToDelete[];     /* $35591 */
extern __far char MsgNoneToLoad[];       /* $355AA */

/*
 * ListCharacterFiles   [$35516]
 * The characters that can be loaded (or deleted) from the save disk or
 * the import directory: their names and their file names in two lists.
 * Both NULL when no save disk is given; when none is found, a message.
 */
void ListCharacterFiles(struct TextLine **names, struct TextLine **files, int16_t deleting)
{
    if (!RequestSaveDisk()) {
        *files = NULL;
        *names = NULL;
        return;
    }
    switch (CharacterSource) {
    case SOURCE_SAVE_DISK:
        ScanCharacterFiles(PatternPc, names, files);
        break;
    case SOURCE_IMPORT:
        ScanCharacterFiles(PatternWho, names, files);
        break;
    }
    if (*names == NULL)
        ShowStatus((int8_t)deleting ? MsgNoneToDelete : MsgNoneToLoad);
}

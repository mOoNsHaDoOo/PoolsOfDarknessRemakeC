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

#define SOURCE_SAVE_DISK 1
#define SOURCE_IMPORT    2

/*
 * ListCharacterFiles   [$35516]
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
        ScanCharacterFiles((int32_t)PatternPc, names, files);
        break;
    case SOURCE_IMPORT:
        ScanCharacterFiles((int32_t)PatternWho, names, files);
        break;
    }
    if (*names == NULL)
        ShowStatus((int32_t)((int8_t)deleting ? MsgNoneToDelete : MsgNoneToLoad));
}

/* scan_character_files.c - module m35270 ($35270-$35516) of the original program.
 *
 * The lists of the characters on the save disk: for each file matching
 * the pattern a line with the character's name (read from the file) and a
 * line with the file name.  Characters are loaded from the save disk, or
 * imported from the "Secret Drawer" of the earlier games (or DF0:).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include <stddef.h>
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"


/* messages of this module (code hunk) */
extern __far char PathSecretDrawer[];    /* $354D2 */
extern __far char MsgPlaceSecretDisk[];  /* $354E6 */
extern __far char OkExitMenuText[];      /* $35505 */
extern __far char PathDf0Save[];         /* $3550D */

#define SOURCE_SAVE_DISK 1
#define SOURCE_IMPORT    2
#define DISK_SAVE        'S'
#define NAME_SIZE        16
#define ENTRY_EXIT       1

/*
 * ReadCharFileName   [$35270]
 * Reads the name of the character from a saved character file.
 */
int32_t ReadCharFileName(int16_t file)
{
    if (FileSeek(file, (int32_t)offsetof(struct Player, name), 0) < 0)
        return 0;
    return FileRead(file, (int32_t)CharNameDest, NAME_SIZE) == NAME_SIZE;
}

/*
 * ReadCharFileNameAt0   [$352b6]
 * The same for a character to import (the name comes first).
 */
int16_t ReadCharFileNameAt0(int16_t file)
{
    return FileRead(file, (int32_t)CharNameDest, NAME_SIZE) == NAME_SIZE;
}

/*
 * ScanCharacterFiles   [$352d8]
 * *names: the names of the characters, *files: their file names (two
 * text lists of the same length).
 */
void ScanCharacterFiles(int32_t pattern, struct TextLine **names, struct TextLine **files)
{
    struct TextLine *name_line, *file_line;
    int32_t file_name;
    int8_t first;
    uint8_t kind;
    char path[80];

    *files = NULL;
    *names = NULL;
    if (CharacterSource == SOURCE_IMPORT) {
        ImportPath = PathSecretDrawer;
        if (!ScanDiskDirFirst(0, (int32_t)ImportPath, pattern, 1, 0)) {
            MenuInitEntries(1);
            if (ChooseMenu((int32_t)MsgPlaceSecretDisk, (uint8_t *)OkExitMenuText, 0, 0) == ENTRY_EXIT)
                return;
            ImportPath = PathDf0Save;
            ScanDiskDirFirst(0, (int32_t)ImportPath, pattern, 1, 0);
        }
    } else {
        ScanDiskDirFirst(DISK_SAVE, 0, pattern, 1, 0);
    }

    file_name = ScanDirNextFiltered(&kind);
    if (file_name == 0)
        return;
    first = 1;
    do {
        if (first) {
            PoolAlloc((uint8_t *)&name_line, sizeof(struct TextLine), TextListPool);
            PoolAlloc((uint8_t *)&file_line, sizeof(struct TextLine), TextListPool);
            if (file_line == NULL) {
                *names = NULL;
                *files = NULL;
                return;
            }
            *files = file_line;
            *names = name_line;
            first = 0;
        } else {
            PoolAlloc((uint8_t *)&name_line->next, sizeof(struct TextLine), TextListPool);
            PoolAlloc((uint8_t *)&file_line->next, sizeof(struct TextLine), TextListPool);
            if (file_line->next == NULL) {
                /* out of lines: the first ones are used again */
                name_line->next = *names;
                *names = (*names)->next;
                file_line->next = *files;
                *files = (*files)->next;
            }
            name_line = name_line->next;
            file_line = file_line->next;
        }
        SetMem((uint8_t *)name_line, sizeof(struct TextLine), 0);
        SetMem((uint8_t *)file_line, sizeof(struct TextLine), 0);
        strcpy(file_line->text, (char *)file_name);
        CharNameDest = name_line;
        switch (CharacterSource) {
        case SOURCE_SAVE_DISK:
            LoadFromDisk(DISK_SAVE, (uint8_t *)file_name, 0, (uint8_t *)ReadCharFileName);
            break;
        case SOURCE_IMPORT:
            strcpy(path, ImportPath);
            AppendPathPart((uint8_t *)path, file_name);
            LoadFromDisk(0, (uint8_t *)path, 0, (uint8_t *)ReadCharFileNameAt0);
            break;
        }
        file_name = ScanDirNextFiltered(&kind);
    } while (file_name != 0);
}

/* load_frame_library.c - module m2c2f0 ($2C2F0-$2C384) of the original
 * program.
 *
 * Loads one picture of a frame library (the frames around the screen
 * areas) into a resource group, through LoadFromDisk and ReadPictureBlock.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char FmtFrameLibrary[];     /* $2C378 "%s.tlb" */
extern __far char FmtFrameGroup[];       /* $2C37F "%s%d" */

/*
 * LoadFrameLibrary   [$2c2f0]
 * Reads picture id of the library "name.tlb" on disk disk_char ('1'...)
 * into the resource group, unless the group "name<id>" is there already.
 */
void LoadFrameLibrary(int16_t disk_char, char *name, int16_t id, int16_t group)
{
    char work[2 * FILE_NAME_SIZE];
    char *library = work;               /* "name.tlb" */
    char *group_name = work + FILE_NAME_SIZE;       /* "name<id>" */

    FormatTo(library, FmtFrameLibrary, name);
    FormatTo(group_name, FmtFrameGroup, name, id);
    if (SetupResourceGroup(group_name, group))
        return;
    PictureLoadName = group_name;
    PictureLoadId = id;
    PictureLoadGroup = group;
    PictureLoadVariant = (int8_t)disk_char - '0';
    PictureLoadMode = READ_INTO_GROUP;
    LoadFromDisk((int8_t)disk_char, library, FILE_READ,
                 FUNCTION_AS(FileCallback, ReadPictureBlock));
}

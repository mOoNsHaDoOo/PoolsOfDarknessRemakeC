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

extern int16_t PictureLoadId;               /* $74D86 number of the picture to read */
extern uint8_t PictureLoadMode;                  /* $74D7C how to read it (0: into the group) */
extern char *PictureLoadName;                  /* $74D7E name of the resource group */
extern int16_t PictureLoadVariant;                   /* $74D82 variant (digit of the disk) */
extern int16_t PictureLoadGroup;                   /* $74D84 resource group receiving it */

extern __far char FmtFrameLibrary[];     /* $2C378 "%s.tlb" */
extern __far char FmtFrameGroup[];       /* $2C37F "%s%d" */

#define READ_INTO_GROUP     0

/*
 * LoadFrameLibrary   [$2c2f0]
 * Reads picture id of the library "name.tlb" on disk disk_char ('1'...)
 * into the resource group, unless the group "name<id>" is there already.
 */
void LoadFrameLibrary(int16_t disk_char, char *name, int16_t id, int16_t group)
{
    char work[158];
    char *library = work;               /* "name.tlb" */
    char *group_name = work + 79;       /* "name<id>" */

    FormatTo((int32_t)library, (int32_t)FmtFrameLibrary, name);
    FormatTo((int32_t)group_name, (int32_t)FmtFrameGroup, name, id);
    if (SetupResourceGroup((int32_t)group_name, group))
        return;
    PictureLoadName = group_name;
    PictureLoadId = id;
    PictureLoadGroup = group;
    PictureLoadVariant = (int8_t)disk_char - '0';
    PictureLoadMode = READ_INTO_GROUP;
    LoadFromDisk((int8_t)disk_char, (uint8_t *)library, 0, (uint8_t *)ReadPictureBlock);
}

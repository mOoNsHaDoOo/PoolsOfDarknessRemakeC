/* load_glib_file.c - module m519c2 ($519C2-$51AD4) of the original program.
 *
 * Loading a GLIB archive (see docs/RESOURCES.md) as a resource group: the
 * file is read whole into the group and converted in place (GlibConvert
 * unpacks its entries); a group already holding the file is reused.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define SIG_GLIB         0x474c4942L    /* 'GLIB' */
#define GLIB_HEADER_SIZE 16
#define FILE_NAME_SIZE   79

/* group that the file being loaded goes into, for ReadGlibCallback */
extern int16_t PendingGlibGroup;

extern __far char GlibExtension[];      /* $51ABA */
extern __far char MsgBadLib[];          /* $51ABE */

/*
 * ReadGlibIntoGroup   [$519c2]
 * Reads size bytes of the open file into a new group and converts them;
 * on failure the group is dropped.  Returns 1 on success.
 */
int8_t ReadGlibIntoGroup(int16_t file, int32_t size, int16_t group)
{
    if (ReadFileIntoGroup(file, size)) {
        if (GlibConvert(group, 0, ResourceSize(group)) >= 0)
            return 1;
    }
    DropLastGroup();
    return 0;
}

/*
 * ReadGlibCallback   [$51a06]
 * LoadFromDisk callback: the whole file into PendingGlibGroup.
 */
int16_t ReadGlibCallback(int16_t file)
{
    int16_t group = PendingGlibGroup;

    return ReadGlibIntoGroup(file, FileSize(file), group);
}

/*
 * LoadGlibFile   [$51a2a]
 * Loads name.GLB from the disk into group (unless the group already holds
 * it) and checks that it is a GLIB archive.
 */
void LoadGlibFile(int16_t disk, char *name, int16_t group)
{
    char file_name[FILE_NAME_SIZE];
    int32_t header[GLIB_HEADER_SIZE / 4];

    strcpy(file_name, name);
    SetFileExtension(file_name, GlibExtension, 0);
    if (!SetupResourceGroup((int32_t)file_name, group)) {
        PendingGlibGroup = group;
        LoadFromDisk((int8_t)disk, (uint8_t *)file_name, 0, (uint8_t *)ReadGlibCallback);
    }
    MoveMem((uint8_t *)ResourceAddr(group), (uint8_t *)header, GLIB_HEADER_SIZE);
    if (header[0] != SIG_GLIB)
        ShowError((int32_t)MsgBadLib, file_name);
}

/* load_picture.c - module m2bff2 ($2BFF2-$2C2F0) of the original program.
 *
 * Pictures: a picture is a slot of PictureSlots (resource group and entry)
 * whose address is kept in a handle variable.  Loading one either reads a
 * tile library ("name.TLB") as a whole, or, for a name ending in a digit,
 * reads one picture of a numbered library through LoadFromDisk with the
 * callback ReadPictureBlock.
 * The first 4 bytes of the module ($2BFF2, LoadPictureEmptyStrings) are not code: they
 * end the string table of the module before (empty strings) and stay in
 * assembler.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct PictureSlot PictureSlots[16];  /* $74D88 */
extern int8_t PictureGroup;                /* $721B0 disk group the pictures are read from */
extern int16_t PictureLoadId;               /* $74D86 number of the picture to read */
extern uint8_t PictureLoadMode;                  /* $74D7C how to read it (READ_*) */
extern char *PictureLoadName;                  /* $74D7E name of the resource group */
extern int16_t PictureLoadVariant;                   /* $74D82 variant: digit at the end of the name */
extern int16_t PictureLoadGroup;                   /* $74D84 resource group receiving it */

extern __far char FmtLibraryName[];      /* $2C2E0 "%s.tlb" */
extern __far char FmtPictureName[];      /* $2C2E7 "%s%d%03d" */

/* PictureLoadMode */
#define READ_INTO_GROUP     0           /* the entry is read into the group */
#define READ_NEW_GLIB       1           /* a new glib with the entry as item 0 */
#define READ_WITH_MASK      2           /* ... and entry id + $80 as item 1 */

#define GLIB_TYPE           0x54494c45  /* 'TILE' */
#define FIRST_GROUP         2           /* resource group of PictureSlots[0] */

/*
 * FreePicture   [$2bff6]
 * Frees the resource of the picture *handle and empties the handle.
 */
void FreePicture(struct PictureSlot **handle)
{
    if (*handle == NULL)
        return;
    if ((*handle)->resource >= 0)
        FreeResource((*handle)->resource);
    (*handle)->resource = -1;
    *handle = NULL;
}

/* gives up a new glib that could not be read */
static int32_t drop_new_glib(void)
{
    FreeResource(PictureLoadGroup);
    ResetResources(PictureLoadName);
    return 0;
}

/*
 * ReadPictureBlock   [$2c020]
 * Callback of LoadFromDisk: finds the picture (PictureLoadId, else
 * PictureLoadId + 100 * variant) in the glib file and reads it as
 * PictureLoadMode says.  1 when read, 0 otherwise.
 */
int32_t ReadPictureBlock(int16_t file)
{
    int16_t entry;
    int32_t offset;

    entry = GlibFileHasEntry(file, PictureLoadId);
    if (entry <= 0) {
        entry = GlibFileHasEntry(file, PictureLoadVariant * 100 + PictureLoadId);
        if (entry <= 0)
            return 0;
    }
    offset = GlibFileSeekItem(file, entry);
    if (offset < 0)
        return 0;

    if (PictureLoadMode == READ_INTO_GROUP) {
        if (!ReadGlibIntoGroup(file, offset, PictureLoadGroup))
            return 0;
        return 1;
    }
    DropLastGroup();
    CreateEmptyGlib((int32_t)PictureLoadName, PictureLoadGroup, GLIB_TYPE);
    GlibInsertItem(PictureLoadGroup, 0, 0);
    if (!GlibReadItem(file, offset, PictureLoadGroup, 0, GLIB_TYPE))
        return drop_new_glib();
    if (PictureLoadMode == READ_WITH_MASK) {
        GlibInsertItem(PictureLoadGroup, 1, 0);
        if (FileSeek(file, 0, 0) < 0)
            return drop_new_glib();
        entry = GlibFileHasEntry(file, PictureLoadId + 0x80);
        if (entry <= 0)
            return drop_new_glib();
        offset = GlibFileSeekItem(file, entry);
        if (offset < 0)
            return drop_new_glib();
        if (!GlibReadItem(file, offset, PictureLoadGroup, 1, GLIB_TYPE))
            return drop_new_glib();
    }
    return 1;
}

/*
 * SetPictureGroup   [$2c166]
 */
void SetPictureGroup(int16_t group)
{
    PictureGroup = (int8_t)group;
}

/*
 * LoadPicture   [$2c16e]
 * Loads into a free picture slot (*handle, freed first) the picture id
 * of the file name.  "NAMEn" reads picture "NAMEnid" (the name cut to 4
 * characters, id in 3 digits) from the library "NAME.tlb"; with kind 3 a
 * new glib is made, with also a mask entry when mask is $F.  Any other
 * name is loaded as a whole tile library.
 * The two names are built in one buffer: the short name in its first 10
 * bytes, the library name after them, as in the original (a long name
 * overflows from one into the other the same way).
 */
void LoadPicture(char *name, int16_t id, int16_t kind, int16_t mask, struct PictureSlot **handle)
{
    char work[89];
    char *short_name = work;
    char *library = work + 10;
    int16_t slot;
    int16_t last;
    int16_t variant;

    if (*handle != NULL)
        FreePicture(handle);
    for (slot = 0; slot < 16 && PictureSlots[slot].resource >= 0; slot++)
        ;
    *handle = &PictureSlots[slot];
    (*handle)->resource = slot + FIRST_GROUP;
    (*handle)->entry = (uint8_t)id;

    last = strlen(name) - 1;
    if (!IsDigitChar(name[last])) {
        LoadTileLibrary(PictureGroup, (int32_t)name, slot + FIRST_GROUP);
        return;
    }
    (*handle)->entry = 0;
    variant = name[last] - '0';
    strcpy(short_name, name);
    short_name[last] = '\0';
    FormatTo((int32_t)library, (int32_t)FmtLibraryName, short_name);
    strcpy(short_name, name);
    short_name[4] = '\0';
    FormatTo((int32_t)short_name, (int32_t)FmtPictureName, short_name, variant, (uint16_t)(uint8_t)id);
    if (SetupResourceGroup((int32_t)short_name, slot + FIRST_GROUP))
        return;
    PictureLoadName = short_name;
    PictureLoadId = (uint8_t)id;
    PictureLoadGroup = slot + FIRST_GROUP;
    PictureLoadVariant = variant;
    PictureLoadMode = ((uint8_t)kind == 3) ? READ_NEW_GLIB : READ_INTO_GROUP;
    if (PictureLoadMode && (uint8_t)mask == 0xf)
        PictureLoadMode = READ_WITH_MASK;
    LoadFromDisk(PictureGroup, (uint8_t *)library, 0, (uint8_t *)ReadPictureBlock);
}

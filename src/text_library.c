/* text_library.c - module m51f66 ($51F66-$52122) of the original program.
 *
 * Text libraries (GLIB archives with the extension BTX) and single entries
 * read from a GLIB file without loading it all.  A text entry whose first
 * byte has bit 7 set is Huffman-coded: the first two bytes hold the length
 * of the text (15 bits), the code follows (docs/RESOURCES.md).  Also the
 * reader of the decode table file.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"

#define TEXT_PACKED      0x80   /* bit 7 of the first byte of a text entry */

/* $51FA0: "BTX", the extension of the text libraries (data in the code hunk) */
extern __far char TextLibExtension[];
extern __far char GlbExtension2[];          /* $520B2 */
extern __far char MsgDecodeOutOfMemory[];   /* $52108 */

/* the entry LoadGlibItem asks ReadGlibItemCallback to read */
extern int16_t GlibItemEntry;                      /* entry number */
extern uint8_t *GlibItemDest;                    /* where to put it */
extern int16_t GlibItemSize;                   /* $75590 bytes read, or <= 0 */

/*
 * LoadTextLibrary   [$51f66]
 * Loads name.BTX (a GLIB archive) into a resource group.
 * Never called by the game (docs/UNUSED.md).
 */
void LoadTextLibrary(int16_t disk, char *name, int16_t group)
{
    char file_name[FILE_NAME_SIZE];

    strcpy(file_name, name);
    SetFileExtension(file_name, TextLibExtension, 0);
    LoadGlibFile((int8_t)disk, file_name, group);
}

/*
 * GlibReadText   [$51fa4]
 * Copies text number entry of the text library in resource group to
 * dest, unpacking it if it is Huffman-coded, and ends it with a 0.
 * Never called by the game (docs/UNUSED.md).
 */
void GlibReadText(int16_t group, int16_t entry, uint8_t *dest)
{
    uint8_t *glib, *text;
    uint16_t length;

    glib = ResourceAddr(group);
    length = (uint16_t)GlibEntrySize(glib, entry);
    text = GlibEntryAddr(glib, entry);
    MoveMem(text, dest, length);
    if (dest[0] & TEXT_PACKED) {
        length = ((dest[0] & 0x7f) << 8) | dest[1];
        BuildTextHuffman();
        HuffmanDecode(text + 2, dest, length, TextHuffmanTable());
    }
    dest[(int16_t)length] = '\0';
}

/*
 * ReadGlibItemCallback   [$52024]
 * LoadFromDisk callback of LoadGlibItem: reads entry GlibItemEntry of the
 * archive file to GlibItemDest.  Returns 1 if it was read whole.
 */
int16_t ReadGlibItemCallback(int16_t file)
{
    GlibItemSize = (int16_t)GlibFileSeekItem(file, GlibItemEntry);
    if (GlibItemSize > 0 && FileRead(file, GlibItemDest, GlibItemSize) == GlibItemSize)
        return 1;
    return 0;
}

/*
 * LoadGlibItem   [$52066]
 * Reads one entry of the GLIB file name.GLB on disk to dest; returns its
 * size (<= 0 if it could not be read).
 * Never called by the game (docs/UNUSED.md).
 */
int16_t LoadGlibItem(int16_t disk, char *name, int16_t entry, uint8_t *dest)
{
    char file_name[FILE_NAME_SIZE];

    GlibItemEntry = entry;
    GlibItemDest = dest;
    strcpy(file_name, name);
    SetFileExtension(file_name, GlbExtension2, 0);
    LoadFromDisk((int8_t)disk, file_name, FILE_READ,
                 FUNCTION_AS(FileCallback, ReadGlibItemCallback));
    return GlibItemSize;
}

/*
 * ReadDecodeTable   [$520b6]
 * LoadFromDisk callback: reads the decode table file into a buffer
 * allocated the first time.  Returns 1 if it was read whole, 0 if not or
 * if there is no memory.  Sic: when the buffer already exists the size is
 * not computed, and the original reads as many bytes as register D2 held
 * on entry (left by the caller).
 */
int32_t ReadDecodeTable(int16_t file)
{
#if defined(POD_FIX_BUGS) || defined(POD_HOST)
    /* fixed: the size of the file also when the buffer exists (host:
     * there is no D2 left by the caller) */
    int16_t size = (int16_t)FileSize(file);

    if (DecodeTableBuffer == NULL) {
#else
    int16_t size = (int16_t)__builtin_getreg(REG_D2);

    if (DecodeTableBuffer == NULL) {
        size = (int16_t)FileSize(file);
#endif
        DecodeTableBuffer = AllocBlockShort(size);
        if (DecodeTableBuffer == NULL) {
            ShowError(MsgDecodeOutOfMemory);
            return 0;
        }
    }
    return FileRead(file, DecodeTableBuffer, size) == size;
}

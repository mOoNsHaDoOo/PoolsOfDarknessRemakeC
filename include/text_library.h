/* text_library.h - module m51f66 ($51F66-$52122): text libraries, single
 * entries of GLIB files, the decode table file.  Hand-written interface of
 * src/text_library.c. */
#ifndef POD_TEXT_LIBRARY_H
#define POD_TEXT_LIBRARY_H

void LoadTextLibrary(int16_t disk, char *name, int16_t group);
void GlibReadText(int16_t group, int16_t entry, uint8_t *dest);
int16_t ReadGlibItemCallback(int16_t file);
int16_t LoadGlibItem(int16_t disk, char *name, int16_t entry, uint8_t *dest);
int32_t ReadDecodeTable(int16_t file);

#endif

/* glib_file_seek_item.h - module m51d52 ($51D52-$51F66): id lookup in a
 * GLIB archive, entries of an archive file.  Hand-written interface of
 * src/glib_file_seek_item.c. */
#ifndef POD_GLIB_FILE_SEEK_ITEM_H
#define POD_GLIB_FILE_SEEK_ITEM_H

int16_t GlibFindId(void *glib, int16_t id);
int16_t GlibFileHasEntry(int16_t file, int16_t id);
int32_t GlibFileSeekItem(int16_t file, int16_t entry);

#endif

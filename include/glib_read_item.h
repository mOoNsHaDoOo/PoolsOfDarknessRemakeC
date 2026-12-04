/* glib_read_item.h - module m52abe ($52ABE-$52D34): reading an entry of a
 * GLIB archive from a file, the LZW decoder.  Hand-written interface of
 * src/glib_read_item.c. */
#ifndef POD_GLIB_READ_ITEM_H
#define POD_GLIB_READ_ITEM_H

/* struct LzwTable: glib_insert.h */

int8_t GlibReadItem(int16_t file, int32_t size, int16_t group, int16_t index, int32_t type);
int8_t LzwOutputCode(uint8_t **dst, int16_t code, struct LzwTable *table);
uint8_t *LzwDecode(int16_t bits, int16_t prev, uint8_t *src, int16_t next_code, uint8_t *end,
                   struct LzwTable *table, uint8_t **dst);

#endif

/* glib_insert.h - module m525da ($525DA-$528BE): the LZW unpacker, new GLIB
 * archives and entries.  Hand-written interface of src/glib_insert.c. */
#ifndef POD_GLIB_INSERT_H
#define POD_GLIB_INSERT_H

#define LZW_CODES        0x400      /* codes are 10 bits long */
#define LZW_FIRST_CODE   0x100      /* codes below stand for a byte */
#define LZW_STATE_LEAF   -1         /* in use, no other code extends it */
#define LZW_STATE_PREFIX 1          /* in use as a prefix */
#define LZW_STATE_FREE   0

/* the LZW dictionary */
struct LzwTable {
    int8_t   state[LZW_CODES];      /* LZW_STATE_ */
    uint8_t  unused[2];             /* cleared by LzwInitTable, never read */
    uint8_t  suffix[LZW_CODES];     /* last byte of the string */
    int16_t  prefix[LZW_CODES];     /* code of the rest (-1 for bytes) */
    int16_t  next_code;             /* the next code to assign */
};

int16_t LzwPruneTable(int16_t keep, struct LzwTable *table, int16_t lowest);
void LzwInitTable(struct LzwTable *table);
uint8_t *LzwUnpack(uint8_t *src, uint8_t *dst, int16_t count, struct LzwTable *table);
void CreateEmptyGlib(char *name, int16_t group, int32_t type);
void GlibInsertItem(int16_t group, int16_t index, int32_t size);

#endif

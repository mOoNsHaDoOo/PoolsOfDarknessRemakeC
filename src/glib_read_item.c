/* glib_read_item.c - module m52abe ($52ABE-$52D34) of the original program.
 *
 * Reading an entry of a GLIB archive in memory from a file, and the
 * decoder of the LZW unpacker (table layout: src/glib_insert.c).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"


#define LZW_CODE_MASK    0x3ff      /* codes are 10 bits long */

typedef int32_t (*GlibConverter)(int16_t group, int32_t offset, int32_t size);

extern int16_t LibSignatureCount;                  /* $77EE4 */
extern int32_t LibSignatures[];                    /* $77EE6 */
extern GlibConverter LibConverters[];           /* $77EF6 */

/*
 * GlibReadItem   [$52abe]
 * Reads size bytes of the open file into entry index of the archive in
 * group (resized first) and runs the converter of the given archive type
 * on it; if the converter changes its size, the offsets of the following
 * entries are corrected (sic: not the archive size in the header).
 * Returns 1 on success, 0 on a read error or if the converter failed.
 */
int8_t GlibReadItem(int16_t file, int32_t size, int16_t group, int16_t index, int32_t type)
{
    int16_t i;
    int32_t new_size, offset;
    int32_t *slot;

    GlibResizeItem(group, index, size - GlibEntrySize((void *)ResourceAddr(group), index));
    if (FileReadLong(file, GlibEntryAddr((void *)ResourceAddr(group), index), size) != size)
        return 0;
    for (i = 0; LibSignatures[i] != type && i < LibSignatureCount; i++)
        ;
    if (i < LibSignatureCount) {
        offset = GlibEntryAddr((void *)ResourceAddr(group), index);
        offset -= ResourceAddr(group);
        new_size = LibConverters[i](group, offset, size);
        if (new_size < 0)
            return 0;
        if (new_size != size) {
            slot = &((struct GlibFile *)ResourceAddr(group))->offsets[index + 1];
            for (i = index + 1; GlibCount((void *)ResourceAddr(group)) >= i; i++) {
                MoveMem((uint8_t *)slot, (uint8_t *)&offset, 4);
                offset += new_size - size;
                MoveMem((uint8_t *)&offset, (uint8_t *)slot, 4);
                slot++;
            }
        }
    }
    return 1;
}

/*
 * LzwOutputCode   [$52bf8]
 * Writes the string of code at *dst (advancing it): the prefix first,
 * recursively.  Returns the first byte of the string.
 */
int8_t LzwOutputCode(uint8_t **dst, int16_t code, struct LzwTable *table)
{
    uint8_t first;

    if (code < LZW_FIRST_CODE) {
        *(*dst)++ = (uint8_t)code;
        return (int8_t)code;
    }
    first = LzwOutputCode(dst, table->prefix[code], table);
    *(*dst)++ = table->suffix[code];
    return (int8_t)first;
}

/*
 * LzwDecode   [$52c4e]
 * Reads 10-bit codes from src until *dst reaches end.  bits holds the
 * last bytes read (6 bits of them still unused on entry), prev the code
 * before.  After each code a new one is made: the previous string plus
 * the first byte of this one, in the next free slot (the table is pruned
 * when it is full).  Returns where the stream continues.
 */
int32_t LzwDecode(int16_t bits, int16_t prev, uint8_t *src, int16_t next_code, int32_t end,
                  struct LzwTable *table, uint8_t **dst)
{
    int16_t unused = 6;        /* bits below the current code */
    int16_t code;
    uint8_t first;
    int8_t *slot;

    while ((uint32_t)*dst < (uint32_t)end) {
        if (unused) {
            bits = (bits << 8) | *src++;
            unused -= 2;
        } else {
            bits = *src++ << 8;
            bits |= *src++;
            unused = 6;
        }
        code = ((uint16_t)bits >> unused) & LZW_CODE_MASK;
        first = LzwOutputCode(dst, code, table);
        if (next_code >= LZW_CODES)
            next_code = LzwPruneTable(prev, table, next_code);
        table->state[prev] = LZW_STATE_PREFIX;
        table->state[next_code] = LZW_STATE_LEAF;
        table->suffix[next_code] = first;
        table->prefix[next_code] = prev;
        /* the next free code */
        slot = &table->state[next_code];
        do
            slot++;
        while (*slot);
        next_code = (int16_t)(slot - table->state);
        prev = code;
    }
    table->next_code = next_code;
    return (int32_t)src;
}

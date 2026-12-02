/* glib_insert.c - module m525da ($525DA-$528BE) of the original program.
 *
 * The LZW unpacker of GLIB archives (packing GLIB_PACK_LZW), and new
 * archives built in memory: an empty archive in a new resource group,
 * an empty entry inserted into one.
 *
 * The LZW table (struct LzwTable, in the TextHuffmanTable buffer) holds
 * 1024 codes; codes 0-255 stand for themselves, the others for a known
 * string (prefix) plus a byte (suffix).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define LZW_PRUNE_MIN    0x55       /* codes freed at least by a prune */


extern __far char MsgInsertInvalidItem[];   /* $52888 */
extern __far char MsgInsertInvalidSize[];   /* $528A3 */

/*
 * LzwPruneTable   [$525da]
 * The table is full: frees the codes that no other code extends (except
 * keep, the code just output) until at least $55 are free.  Every pass
 * the codes found as prefixes become leaves again and are marked anew
 * from the codes still in use.  Returns lowest, lowered to the first code
 * freed.
 */
int16_t LzwPruneTable(int16_t keep, struct LzwTable *table, int16_t lowest)
{
    int16_t code;
    int16_t freed = 0;
    int8_t *state;

    do {
        state = &table->state[LZW_FIRST_CODE];
        for (code = LZW_FIRST_CODE; code < LZW_CODES; code++, state++) {
            if (*state < 0 && code != keep) {
                *state = LZW_STATE_FREE;
                freed++;
                if (code < lowest)
                    lowest = code;
            } else if (*state > 0) {
                *state = LZW_STATE_LEAF;
            }
        }
        state = &table->state[LZW_FIRST_CODE];
        for (code = LZW_FIRST_CODE; code < LZW_CODES; code++, state++) {
            if (*state != LZW_STATE_FREE)
                table->state[table->prefix[code]] = LZW_STATE_PREFIX;
        }
    } while (freed < LZW_PRUNE_MIN);
    return lowest;
}

/*
 * LzwInitTable   [$52658]
 * Codes 0-255 are the bytes themselves, all the others are free.
 */
void LzwInitTable(struct LzwTable *table)
{
    int16_t i;

    SetMem((uint8_t *)table->state, 0x100, -1);
    SetMem((uint8_t *)&table->state[LZW_FIRST_CODE], 0x300, 0);
    SetMem(table->unused, 2, 0);
    for (i = 0; i < 0x100; i++)
        table->suffix[i] = (uint8_t)i;
    SetMem((uint8_t *)table->prefix, 0x200, -1);        /* codes 0-255 */
    table->next_code = LZW_FIRST_CODE;
}

/*
 * LzwUnpack   [$526c6]
 * Unpacks the LZW stream at src into count bytes at dst; returns where the
 * stream continues.  The codes are 10 bits long; the first one is in the
 * high bits of the first two bytes (it is a byte), the other 6 bits start
 * the stream LzwDecode reads.
 */
int32_t LzwUnpack(uint8_t *src, uint8_t *dst, int16_t count, struct LzwTable *table)
{
    int32_t end = (int32_t)dst + count;
    uint16_t bits;
    int16_t first;

    bits = *src++ << 8;
    bits |= *src++;
    first = bits >> 6;
    LzwOutputCode(&dst, first, table);
    return LzwDecode(bits, first, src, table->next_code, end, table, &dst);
}

/*
 * CreateEmptyGlib   [$5271e]
 * Sets up a resource group for name holding a GLIB archive of the given
 * type with no entries (unless the group already holds it).
 */
void CreateEmptyGlib(char *name, int16_t group, int32_t type)
{
    int32_t end_offset;
    struct GlibHeader header;

    if (!SetupResourceGroup((int32_t)name, group)) {
        header.magic = GLIB_MAGIC;
        end_offset = sizeof(header) + 4;
        header.file_size = sizeof(header) + 4;
        header.count = 0;
        header.packing = 0;
        header.index_type = 0;
        header.type = type;
        AppendToLastGroup((int32_t)&header, sizeof(header));
        AppendToLastGroup((int32_t)&end_offset, 4);
    }
}

/*
 * GlibInsertItem   [$5277e]
 * Inserts a new entry of size bytes (whatever was there) as entry number
 * index of the archive in group: one more offset in the table, the data
 * of the following entries moves up.
 */
void GlibInsertItem(int16_t group, int16_t index, int32_t size)
{
    struct GlibHeader header;
    uint8_t *glib;
    int32_t *slot;
    int32_t offset, insert_at;
    int16_t i, count;

    glib = (uint8_t *)ResourceAddr(group);
    if (index < 0 || GlibCount(glib) < index)
        ShowError((int32_t)MsgInsertInvalidItem, index);
    if (size < 0)
        ShowError((int32_t)MsgInsertInvalidSize, size);
    MoveMem(glib, (uint8_t *)&header, sizeof(header));
    count = ++header.count;
    header.file_size += size + 4;
    MoveMem((uint8_t *)&header, glib, sizeof(header));
    ResourceShift(group, (int32_t)sizeof(struct GlibHeader) + (int32_t)(index + 1) * sizeof(int32_t), 4);
    slot = ((struct GlibFile *)ResourceAddr(group))->offsets;
    for (i = 0; i <= count; i++, slot++) {
        /* the new slot (index + 1) keeps the previous offset */
        if (i != index + 1) {
            MoveMem((uint8_t *)slot, (uint8_t *)&offset, 4);
            offset += 4;
        }
        if (i == index)
            insert_at = offset;
        else if (i > index)
            offset += size;
        MoveMem((uint8_t *)&offset, (uint8_t *)slot, 4);
    }
    ResourceShift(group, insert_at, size);
}

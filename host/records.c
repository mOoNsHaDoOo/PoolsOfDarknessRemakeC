/* records.c - the records of the game files on the host (docs/PORTING.md,
 * phase 3, records and saved games; include/pod_records.h).
 *
 * The files keep the layout of the Amiga.  A record is converted with the
 * table that tools/gen_records.py generates from the C structure
 * (build/host/records_table.c): each number from big-endian (or little-endian:
 * the monster file of the PC version) into the host field of its size,
 * each pointer as the address of the 32-bit value of the file
 * (LONG_TO_ADDR: in a character file the item pointer holds a count, the
 * effect pointer "there are effects"), and written back as the 32-bit
 * number of its address (ADDR_TO_ULONG: its offset in the window of the
 * memory of the game, host/memory.c), so that any value goes through
 * unchanged.  The bytes of the host structure that the file does not have
 * (alignment) are left as they are.
 */
#include <string.h>
#include "host.h"
#include "pod_records.h"

#define RECORD_MAX  512                 /* the largest record of a file */

static uint32_t get(const uint8_t *p, int size, int little)
{
    uint32_t v = 0;
    int i;

    for (i = 0; i < size; i++)
        v |= (uint32_t)p[little ? i : size - 1 - i] << (8 * i);
    return v;
}

static void put(uint8_t *p, int size, uint32_t v)
{
    int i;

    for (i = 0; i < size; i++)
        p[size - 1 - i] = (uint8_t)(v >> (8 * i));
}

/* a number of the file into a host field: sign-extended for a signed one
 * (an int of 16 bits that is an int of 32 on the host) */
static void store(uint8_t *h, const struct HostRecordField *f, uint32_t v)
{
    uint64_t w = v;

    if (f->kind == 2 && f->host_size == sizeof(void *)) {
        void *ptr = LONG_TO_ADDR(void *, v);

        memcpy(h, &ptr, sizeof(ptr));
        return;
    }
    if (f->kind == 1 && f->size < 4 && (v & (1u << (8 * f->size - 1))))
        w |= ~(uint64_t)0 << (8 * f->size);
    else if (f->kind == 1 && f->size == 4 && (v & 0x80000000u))
        w |= ~(uint64_t)0 << 32;
    switch (f->host_size) {
    case 1: { uint8_t x = (uint8_t)w; memcpy(h, &x, 1); break; }
    case 2: { uint16_t x = (uint16_t)w; memcpy(h, &x, 2); break; }
    case 4: { uint32_t x = (uint32_t)w; memcpy(h, &x, 4); break; }
    default: memcpy(h, &w, 8); break;
    }
}

static uint32_t load(const uint8_t *h, const struct HostRecordField *f)
{
    switch (f->host_size) {
    case 1: return *h;
    case 2: { uint16_t x; memcpy(&x, h, 2); return x; }
    case 4: { uint32_t x; memcpy(&x, h, 4); return x; }
    default: {
        uint64_t x;

        if (f->kind == 2) {
            void *ptr;

            memcpy(&ptr, h, sizeof(ptr));
            return ADDR_TO_ULONG(ptr);
        }
        memcpy(&x, h, 8);
        return (uint32_t)x;
    }
    }
}

/* the fields in the first `limit' bytes of the file record */
static void from_file(int16_t rec, uint8_t *dst, const uint8_t *src, int little, int limit)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    int i, n;

    for (i = 0; i < r->field_count; i++) {
        const struct HostRecordField *f = &r->fields[i];

        if (f->size == 1 && f->host_size == 1) {
            n = f->offset + f->count <= limit ? f->count : limit - f->offset;
            if (n > 0)
                memmove(dst + f->host_offset, src + f->offset, (size_t)n);
            continue;
        }
        for (n = 0; n < f->count && f->offset + (n + 1) * f->size <= limit; n++)
            store(dst + f->host_offset + n * f->host_size, f,
                  get(src + f->offset + n * f->size, f->size, little));
    }
}

void HostRecordFromFile(int16_t rec, void *host, const void *file, int16_t little_endian)
{
    from_file(rec, host, file, little_endian, HostRecordTable[rec].size);
}

void HostRecordToFile(int16_t rec, void *file, const void *host)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    const uint8_t *src = host;
    uint8_t *dst = file;
    int i, n;

    for (i = 0; i < r->field_count; i++) {
        const struct HostRecordField *f = &r->fields[i];

        if (f->size == 1 && f->host_size == 1) {
            memmove(dst + f->offset, src + f->host_offset, f->count);
            continue;
        }
        for (n = 0; n < f->count; n++)
            put(dst + f->offset + n * f->size, f->size,
                load(src + f->host_offset + n * f->host_size, f));
    }
}

/*
 * One record: the file has r->size bytes.  The caller of the original
 * compares the result with the length it passed (the size of the record
 * in the original, sizeof of the host structure or a constant): it gets
 * that length back when the whole record was read.  A short read leaves
 * the fields it got whole in the record (FileRead on the Amiga leaves
 * the bytes it got).
 */
int16_t HostRecordRead(int16_t slot, void *host, int16_t length, int16_t rec)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    uint8_t buf[RECORD_MAX];
    int16_t got;

    got = FileRead(slot, buf, (int16_t)r->size);
    if (got > 0)
        from_file(rec, host, buf, 0, got);
    HOST_TRACE("record %s read: %d of %d bytes", r->name, got, r->size);
    return got == (int16_t)r->size ? length : got;
}

int16_t HostRecordWrite(int16_t slot, void *host, int16_t length, int16_t rec)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    uint8_t buf[RECORD_MAX];
    int16_t put_bytes;

    memset(buf, 0, sizeof(buf));
    HostRecordToFile(rec, buf, host);
    put_bytes = FileWrite(slot, buf, (int16_t)r->size);
    HOST_TRACE("record %s written: %d of %d bytes", r->name, put_bytes, r->size);
    return put_bytes == (int16_t)r->size ? length : put_bytes;
}

/* the numbers of an array of records with the same layout in memory as in
 * the file, swapped in place (big-endian <-> host); the bytes of a part
 * record at the end are not touched */
void HostRecordsSwap(void *host, int32_t length, int16_t rec)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    uint8_t *p = host;
    uint8_t tmp[RECORD_MAX];
    int32_t pos;

    if (r->size != r->host_size)
        HostFatal("records: %s has another size in memory", r->name);
    for (pos = 0; pos + r->size <= length; pos += r->size) {
        memcpy(tmp, p + pos, r->size);
        HostRecordFromFile(rec, p + pos, tmp, 0);
    }
}

int16_t HostRecordsRead(int16_t slot, void *host, int16_t length, int16_t rec)
{
    int16_t got = FileRead(slot, host, length);

    if (got > 0)
        HostRecordsSwap(host, got, rec);
    return got;
}

/* written from a copy: the records in memory stay in the host order */
int16_t HostRecordsWrite(int16_t slot, void *host, int16_t length, int16_t rec)
{
    uint8_t *copy;
    int16_t put_bytes;

    if (length <= 0)
        return FileWrite(slot, host, length);
    copy = HostAlloc((size_t)length);
    memcpy(copy, host, (size_t)length);
    HostRecordsSwap(copy, length, rec);
    put_bytes = FileWrite(slot, copy, length);
    HostFree(copy);
    return put_bytes;
}

/* RECORD_OFFSET: the field of the record that is at host_offset in memory,
 * and its offset in the file */
int32_t HostRecordFileOffset(int16_t rec, int32_t host_offset)
{
    const struct HostRecord *r = &HostRecordTable[rec];
    int i;

    for (i = 0; i < r->field_count; i++) {
        const struct HostRecordField *f = &r->fields[i];
        int32_t inside = host_offset - f->host_offset;

        if (inside >= 0 && inside < f->count * f->host_size && inside % f->host_size == 0)
            return f->offset + inside / f->host_size * f->size;
    }
    HostFatal("records: no field of %s at %d", r->name, (int)host_offset);
    return 0;
}

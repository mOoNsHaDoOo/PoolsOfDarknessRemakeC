/* test_records.c - the byte order helpers of include/pod_endian.h and the
 * record converters of host/records.c with the tables tools/gen_records.py
 * generates (docs/PORTING.md, phases 3 and 7), on synthetic records:
 * build/portable/records_expect.h comes from tools/structs.json through
 * tests/portable/gen_records_expect.py (made-up bytes, no game data).
 *
 * For Effect, Item and Player: the file record into the host structure
 * (big-endian, and little-endian as the PC monster file), every field
 * checked; back to the file layout, byte for byte the same record; the
 * part record of an item (REC_ItemDisk); one record through FileRead and
 * FileWrite, also cut short; arrays of numbers swapped in place;
 * RECORD_OFFSET.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "host.h"
#include "pod_records.h"

/* ---- what host/memory.c and host/records.c need of the rest */
int HostTraceOn;

void HostTrace(const char *fmt, ...)
{
    (void)fmt;
}

void HostFatal(const char *fmt, ...)
{
    fprintf(stderr, "test_records: HostFatal: %s\n", fmt);
    exit(3);
}

/* FileRead and FileWrite of the game (src/format_strings.c) on a buffer */
static uint8_t file_buf[1024];
static int file_pos, file_len;

int16_t FileRead(int16_t slot, void *buffer, int16_t length)
{
    int n = file_len - file_pos < length ? file_len - file_pos : length;

    (void)slot;
    memcpy(buffer, file_buf + file_pos, (size_t)n);
    file_pos += n;
    return (int16_t)n;
}

int16_t FileWrite(int16_t slot, void *buffer, int16_t length)
{
    (void)slot;
    memcpy(file_buf + file_pos, buffer, (size_t)length);
    file_pos += length;
    if (file_pos > file_len)
        file_len = file_pos;
    return length;
}

#define CHECK_FIELD(got, want, name) do { \
        long long g_ = (long long)(got), w_ = (long long)(want); \
        test_checks++; \
        if (g_ != w_) { \
            test_failures++; \
            if (test_failures <= 40) \
                fprintf(stderr, "test_records: %s is %lld, expected %lld\n", name, g_, w_); \
        } } while (0)
/* a pointer of a record: the address of its 32-bit number (NULL for 0) */
#define CHECK_PTR(ptr, n) do { \
        CHECK_EQ(ADDR_TO_ULONG(ptr), (n)); \
        CHECK((n) != 0 || (ptr) == NULL); } while (0)

#include "records_expect.h"

/* ---- pod_endian.h */
static void test_endian(void)
{
    static const uint8_t bytes[9] = { 0x00, 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0 };
    uint8_t out[8];
    uint16_t w;
    uint32_t l;
    int16_t sw;
    int32_t sl;
    const uint16_t one = 1;

    /* the host build assumes a little-endian processor (pod_endian.h) */
    CHECK_EQ(*(const uint8_t *)&one, 1);
    CHECK_EQ(POD_SWAP16(0x1234), 0x3412);
    CHECK_EQ(POD_SWAP32(0x12345678UL), 0x78563412UL);
    CHECK_EQ(BE_GET16U(bytes + 1), 0x1234);
    CHECK_EQ(BE_GET16U(bytes + 2), 0x3456);         /* not aligned */
    CHECK_EQ(BE_GET16(bytes + 5), (int16_t)0x9abc);
    CHECK(BE_GET16(bytes + 5) < 0);
    CHECK_EQ((uint32_t)BE_GET32(bytes + 1), 0x12345678UL);
    CHECK_EQ((uint32_t)BE_GET32(bytes + 3), 0x56789abcUL);
    CHECK(BE_GET32(bytes + 5) < 0);
    memcpy(&w, bytes + 1, 2);
    CHECK_EQ(BE16U(w), 0x1234);
    memcpy(&sw, bytes + 5, 2);
    CHECK_EQ(BE16(sw), (int16_t)0x9abc);
    memcpy(&l, bytes + 1, 4);
    CHECK_EQ(BE32U(l), 0x12345678UL);
    memcpy(&sl, bytes + 5, 4);
    CHECK_EQ((uint32_t)BE32(sl), 0x9abcdef0UL);
    BE_SWAP32(sl);
    CHECK_EQ((uint32_t)sl, 0x9abcdef0UL);
    BE_SWAP16(w);
    CHECK_EQ(w, 0x1234);
    memset(out, 0, sizeof(out));
    BE_PUT16(out + 1, 0xbeef);
    BE_PUT32(out + 3, 0xcafef00dUL);
    CHECK_EQ(out[0], 0);
    CHECK_EQ(out[1], 0xbe);
    CHECK_EQ(out[2], 0xef);
    CHECK_EQ(out[3], 0xca);
    CHECK_EQ(out[4], 0xfe);
    CHECK_EQ(out[5], 0xf0);
    CHECK_EQ(out[6], 0x0d);
    CHECK_EQ(out[7], 0);
    BE_PUT16(out, -2);
    CHECK_EQ(BE_GET16(out), -2);
}

/* ---- one structure both ways */
#define ROUND_TRIP(Type, rec) do { \
        struct Type h; \
        uint8_t back[FILE_##rec##_SIZE + 8]; \
        memset(&h, 0xee, sizeof(h)); \
        HostRecordFromFile(REC_##Type, &h, file_##Type, 0); \
        expect_##Type(&h, 0, 0, FILE_##rec##_SIZE); \
        memset(back, 0x77, sizeof(back)); \
        HostRecordToFile(REC_##Type, back, &h); \
        CHECK(memcmp(back, file_##Type, FILE_##rec##_SIZE) == 0); \
        CHECK_EQ(back[FILE_##rec##_SIZE], 0x77); \
        memset(&h, 0xee, sizeof(h)); \
        HostRecordFromFile(REC_##Type, &h, file_##Type, 1); \
        expect_##Type(&h, 1, 0, FILE_##rec##_SIZE); \
        CHECK_EQ(HostRecordTable[REC_##Type].size, FILE_##rec##_SIZE); \
        CHECK_EQ(HostRecordTable[REC_##Type].host_size, sizeof(struct Type)); \
    } while (0)

static void test_structures(void)
{
    ROUND_TRIP(Effect, EFFECT);
    ROUND_TRIP(Item, ITEM);
    ROUND_TRIP(Player, PLAYER);
    printf("test_records: struct Player %d bytes in a file, %d in memory\n",
           (int)HostRecordTable[REC_Player].size, (int)sizeof(struct Player));
}

/* REC_ItemDisk: the part of an Item from `type' up to `contents' */
static void test_item_disk(void)
{
    struct Item h;
    uint8_t back[FILE_ITEM_SIZE];
    int lo = (int)RECORD_OFFSET(Item, type), hi = (int)RECORD_OFFSET(Item, contents);
    size_t i;
    int untouched = 1;

    CHECK_EQ(lo, 46);
    CHECK_EQ(hi, 66);
    CHECK_EQ(HostRecordTable[REC_ItemDisk].size, hi - lo);
    memset(&h, 0xee, sizeof(h));
    HostRecordFromFile(REC_ItemDisk, &h.type, file_Item + lo, 0);
    expect_Item(&h, 0, lo, hi);
    for (i = 0; i < sizeof(h.name); i++)
        if ((uint8_t)h.name[i] != 0xee)
            untouched = 0;
    CHECK(untouched);
    memset(back, 0, sizeof(back));
    HostRecordToFile(REC_ItemDisk, back + lo, &h.type);
    CHECK(memcmp(back + lo, file_Item + lo, (size_t)(hi - lo)) == 0);
    CHECK_EQ(back[lo - 1], 0);
    CHECK_EQ(back[hi], 0);
}

/* FILE_READ_RECORD and FILE_WRITE_RECORD of a Player, whole and cut short */
static void test_read_write(void)
{
    struct Player h, h2;
    int16_t got;

    memcpy(file_buf, file_Player, FILE_PLAYER_SIZE);
    file_pos = 0;
    file_len = FILE_PLAYER_SIZE;
    memset(&h, 0, sizeof(h));
    got = FILE_READ_RECORD(0, &h, (int16_t)sizeof(h), Player);
    CHECK_EQ(got, sizeof(h));               /* the length the caller passed */
    expect_Player(&h, 0, 0, FILE_PLAYER_SIZE);
    memset(file_buf, 0, sizeof(file_buf));
    file_pos = file_len = 0;
    got = FILE_WRITE_RECORD(0, &h, (int16_t)sizeof(h), Player);
    CHECK_EQ(got, sizeof(h));
    CHECK_EQ(file_len, FILE_PLAYER_SIZE);
    CHECK(memcmp(file_buf, file_Player, FILE_PLAYER_SIZE) == 0);
    /* 100 bytes only: the fields in them, the rest as it was */
    memcpy(file_buf, file_Player, FILE_PLAYER_SIZE);
    file_pos = 0;
    file_len = 100;
    memset(&h2, 0xee, sizeof(h2));
    got = FILE_READ_RECORD(0, &h2, (int16_t)sizeof(h2), Player);
    CHECK_EQ(got, 100);
    expect_Player(&h2, 0, 0, 100);
    CHECK_EQ(h2.hp, 0xee);
    CHECK_EQ((uint8_t)h2.name[3], file_Player[99]);     /* the name starts at 96: */
    CHECK_EQ((uint8_t)h2.name[4], 0xee);                /* 4 bytes of it came */
}

/* arrays of numbers, swapped in place; a part number at the end as it is */
static void test_arrays(void)
{
    uint8_t words[7] = { 0x12, 0x34, 0xff, 0xfe, 0x00, 0x01, 0x99 };
    uint8_t longs[9] = { 0x12, 0x34, 0x56, 0x78, 0x80, 0x00, 0x00, 0x01, 0x55 };
    uint16_t w[3];
    uint32_t l[2];

    HostRecordsSwap(words, 7, REC_Word);
    memcpy(w, words, 6);
    CHECK_EQ(w[0], 0x1234);
    CHECK_EQ(w[1], 0xfffe);
    CHECK_EQ(w[2], 0x0001);
    CHECK_EQ(words[6], 0x99);
    HostRecordsSwap(longs, 9, REC_Long);
    memcpy(l, longs, 8);
    CHECK_EQ(l[0], 0x12345678UL);
    CHECK_EQ(l[1], 0x80000001UL);
    CHECK_EQ(longs[8], 0x55);
}

static void test_offsets(void)
{
    CHECK_EQ(RECORD_OFFSET(Player, next), 0);
    CHECK_EQ(RECORD_OFFSET(Player, experience), 68);
    CHECK_EQ(RECORD_OFFSET(Player, name), 96);
    CHECK_EQ(RECORD_OFFSET(Player, memorized), 204);
    CHECK_EQ(RECORD_OFFSET(Player, hp), 401);
    CHECK_EQ(RECORD_OFFSET(Item, value), 60);
    CHECK_EQ(RECORD_OFFSET(Effect, next), 6);
}

int main(void)
{
    HostMemoryInit();                   /* the window of the pointers */
    test_endian();
    test_structures();
    test_item_disk();
    test_read_write();
    test_arrays();
    test_offsets();
    return test_done("test_records");
}

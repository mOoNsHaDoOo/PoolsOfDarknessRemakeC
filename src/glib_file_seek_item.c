/* glib_file_seek_item.c - module m51d52 ($51D52-$51F66) of the original
 * program.
 *
 * Entry 0 of some GLIB archives is an id table: a word with the number of
 * records, then records of two words (id, number of the entry holding
 * it).  Looking up an id in an archive in memory or still in its file, and
 * positioning an open archive file at the start of one of its entries.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define SEEK_FROM_START    0
#define SEEK_FROM_CURRENT  1


extern __far char MsgSeekBadLib[];      /* $51F36 */
extern __far char MsgSeekInvalidItem[]; /* $51F50 */

/*
 * GlibFindId   [$51d52]
 * Entry number that holds id in an archive in memory, -1 if none.
 */
int16_t GlibFindId(void *glib, int16_t id)
{
    struct GlibIdTable *table;
    struct GlibIdRecord *next;
    int16_t left;
    struct GlibIdRecord rec;

    table = (struct GlibIdTable *)GlibEntryAddr(glib, 0);
    MoveMem((uint8_t *)&table->count, (uint8_t *)&left, 2);
    next = table->records;
    while (--left >= 0) {
        MoveMem((uint8_t *)next, (uint8_t *)&rec, 4);
        next++;
        if (rec.id == id)
            return rec.entry;
    }
    return -1;
}

/*
 * GlibFileHasEntry   [$51db6]
 * The same lookup in an open archive file, whose position is restored.
 * Returns the entry number, 0 if the id is not there, -1 on a read error
 * (the file is then left where the error happened).
 */
int16_t GlibFileHasEntry(int16_t file, int16_t id)
{
    int32_t start;
    int16_t left;
    struct GlibIdRecord rec;

    start = FileSeek(file, 0, SEEK_FROM_CURRENT);
    if (GlibFileSeekItem(file, 0) <= 0 || FileRead(file, (int32_t)&left, 2) != 2)
        return -1;
    while (--left >= 0) {
        if (FileRead(file, (int32_t)&rec, 4) != 4)
            return -1;
        if (rec.id == id) {
            FileSeek(file, start, SEEK_FROM_START);
            return rec.entry;
        }
    }
    FileSeek(file, start, SEEK_FROM_START);
    return 0;
}

/*
 * GlibFileSeekItem   [$51e4e]
 * The open file is at the start of a GLIB archive: moves to the start of
 * entry number entry and returns its size; -1 on a read or seek error or
 * if the archive is not a plain one (packed), 0 if the entry number
 * is not valid.
 */
int32_t GlibFileSeekItem(int16_t file, int16_t entry)
{
    int32_t offsets[2];        /* this entry, the next one */
    struct GlibHeader header;
    int32_t start, pos;

    start = FileSeek(file, 0, SEEK_FROM_CURRENT);
    if (FileRead(file, (int32_t)&header, sizeof(header)) != sizeof(header))
        return -1;
    if (header.magic != GLIB_MAGIC || header.packing != 0) {
        ShowError((int32_t)MsgSeekBadLib, (int16_t)header.packing);
        return -1;
    }
    if (entry < 0 || entry >= header.count) {
        ShowError((int32_t)MsgSeekInvalidItem, entry, header.count);
        return 0;
    }
    pos = start + (int32_t)sizeof(header) + (int32_t)entry * sizeof(int32_t);  /* offsets[entry] */
    if (FileSeek(file, pos, SEEK_FROM_START) != pos
            || FileRead(file, (int32_t)offsets, 8) != 8)
        return -1;
    if (FileSeek(file, start + offsets[0], SEEK_FROM_START) < 0)
        return -1;
    return offsets[1] - offsets[0];
}

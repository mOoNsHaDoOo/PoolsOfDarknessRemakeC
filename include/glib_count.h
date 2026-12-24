/* glib_count.h - module m51ad4 ($51AD4-$51B2A): number of entries of a
 * GLIB archive.  Hand-written interface of src/glib_count.c; also the
 * archive header shared by the GLIB modules (docs/RESOURCES.md). */
#ifndef POD_GLIB_COUNT_H
#define POD_GLIB_COUNT_H

#define GLIB_MAGIC  0x474c4942L     /* 'GLIB' */
#define TILE_MAGIC  0x54494c45      /* 'TILE': type of the picture glibs, signature
                                       of the tile libraries */

/* first 16 bytes of a GLIB archive; the entry offsets follow (a int32_t
 * each, from the start of the archive; one more than count, the last one
 * is the end) */
struct GlibHeader {
    int32_t  magic;            /* GLIB_MAGIC */
    int32_t  file_size;        /* +$04 size of the whole archive (unpacked) */
    int16_t  count;            /* +$08 entries */
    int8_t  packing;          /* +$0A 0, or how the archive is packed (GLIB_PACK_) */
    int8_t  index_type;       /* +$0B non zero: entry 0 is an id table (not converted) */
    int32_t  type;             /* +$0C signature of the content (LibSignatures) */
};

/* GlibHeader.packing: how the data after the header is packed */
#define GLIB_PACK_NONE      0
#define GLIB_PACK_BITS      1   /* UnpackBits (PackBits) */
#define GLIB_PACK_HUFFMAN   2   /* HuffmanDecode with the decode table file */
#define GLIB_PACK_LZW       3   /* LzwUnpack */
#define GLIB_PACK_TEXT      4   /* HuffmanDecode with the text table */
#define GLIB_PACK_LZ        5   /* UnpackLZ */

/* a whole archive: the header, then the offsets of the entries from the
 * start of the archive (count + 1 of them, the last one is the end) */
struct GlibFile {
    struct GlibHeader header;
    int32_t offsets[1];
};

/* entry 0 of some archives: a table of ids (glib_file_seek_item.c) */
struct GlibIdRecord {
    int16_t id;             /* id looked for (GlibFindId, GlibFileHasEntry) */
    int16_t entry;          /* number of the entry holding it */
};
struct GlibIdTable {
    int16_t count;          /* records that follow */
    struct GlibIdRecord records[1];
};

int16_t GlibCount(void *glib);

/* GLIB_HEADER_SWAP(header): a header copied out of an archive (which
 * keeps the big-endian order of the file, pod_endian.h) in the order of the
 * CPU, or back before it is copied in; nothing on the Amiga */
#ifdef POD_HOST
void GlibHeaderSwap(struct GlibHeader *header);
#define GLIB_HEADER_SWAP(header)  GlibHeaderSwap(&(header))
#else
#define GLIB_HEADER_SWAP(header)
#endif

#endif

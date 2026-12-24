/* glib_convert.c - module m5227a ($5227A-$525DA) of the original program.
 *
 * A GLIB archive just read into a resource group is prepared in place: a
 * packed archive is unpacked (the group grows to make room), then every
 * entry is passed to the converter registered for the archive type
 * (RegisterLibSignature), which may change its size; the entry offsets
 * and the archive size are corrected as the entries move.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

#define MAX_CHUNK  0x2000   /* bytes unpacked per call */


extern __far char MsgConvertBadHeader[];        /* $525A8 */
extern __far char MsgInvalidLibHeader[];        /* $525C3 */

/* the archive at offset in resource group */
#define glib_at(group, offset) ((struct GlibFile *)(ResourceAddr(group) + (offset)))

/*
 * UnpackLZBlock   [$5227a]
 * Unpacker of GLIB_PACK_LZ: the whole stream at once, size not used (the
 * original passes it on to UnpackLZ, which ignores it).
 */
uint8_t *UnpackLZBlock(uint8_t *src, uint8_t *dst, int16_t size)
{
    return UnpackLZ(src, dst);
}

/*
 * GlibUnpackEntry   [$52290]
 * Unpacks the archive at offset in group (packed_size bytes, unpacked_size
 * when unpacked) in place.  The packed data starts with a word: extra room
 * the unpacker needs.  Room is inserted right after the header (the size
 * difference plus that extra room), which moves the packed data to the
 * end; it is then unpacked front to back into the space after the header,
 * in chunks, and finally the extra room left at the end is removed.
 */
void GlibUnpackEntry(int16_t group, int32_t offset, int32_t packed_size, int32_t unpacked_size,
                     int16_t method)
{
    int32_t left = unpacked_size - sizeof(struct GlibHeader);
    int32_t grow = unpacked_size - packed_size;
    int16_t chunk;
    int16_t extra;
    uint8_t *src, *dst;

    dst = (uint8_t *)glib_at(group, offset)->offsets;   /* the data after the header */
    MoveMem(dst, &extra, 2);
    BE_SWAP16(extra);
    grow += extra;
    ResourceShift(group, offset + sizeof(struct GlibHeader), grow);
    dst = (uint8_t *)glib_at(group, offset)->offsets;
    src = dst + grow + 2;
    if (method == GLIB_PACK_LZW)
        LzwInitTable(TextHuffmanTable());
    else if (method == GLIB_PACK_TEXT)
        BuildTextHuffman();
    while (left > 0) {
        chunk = left > MAX_CHUNK ? MAX_CHUNK : (int16_t)left;
        switch ((uint16_t)method) {
        case GLIB_PACK_BITS:
            src = UnpackBits(src, dst, chunk);
            break;
        case GLIB_PACK_HUFFMAN:
            src = HuffmanDecode(src, dst, chunk, DecodeTableBuffer);
            break;
        case GLIB_PACK_LZW:
            src = LzwUnpack(src, dst, chunk, TextHuffmanTable());
            break;
        case GLIB_PACK_TEXT:
            src = HuffmanDecode(src, dst, chunk, TextHuffmanTable());
            break;
        case GLIB_PACK_LZ:
            src = UnpackLZBlock(src, dst, chunk);
            break;
        }
        dst += chunk;
        left -= chunk;
    }
    ResourceShift(group, offset + unpacked_size, -(int32_t)extra);
}

/*
 * GlibConvert   [$523f0]
 * Prepares the archive at offset in group, size bytes long: unpacks it,
 * converts its entries.  Returns the final size of the archive, -1 if the
 * header is not valid, 0 if a converter failed.
 */
int32_t GlibConvert(int16_t group, int32_t offset, int32_t size)
{
    struct GlibHeader header;
    int32_t next;              /* offset of the next entry */
    int32_t start;             /* offset of the entry being converted */
    int32_t new_size;
    int32_t growth;            /* bytes the entries grew so far */
    GlibConverter convert;
    int16_t i;
    struct GlibFile *archive;
    int32_t *slot;

    archive = glib_at(group, offset);
    MoveMem(archive, &header, sizeof(header));
    GLIB_HEADER_SWAP(header);
    if (header.magic != GLIB_MAGIC)
        ShowError(MsgConvertBadHeader);
    if (header.packing) {
        GlibUnpackEntry(group, offset, size, header.file_size, header.packing);
        size = header.file_size;
        header.packing = GLIB_PACK_NONE;
        archive = glib_at(group, offset);
    }
    if (header.file_size & 1)           /* the file was padded to even */
        header.file_size++;
    if (header.magic != GLIB_MAGIC || header.file_size != size) {
        ShowError(MsgInvalidLibHeader);
        return -1;
    }
    for (i = 0; LibSignatures[i] != header.type && i < LibSignatureCount; i++)
        ;
    if (i < LibSignatureCount) {
        convert = LibConverters[i];
        slot = archive->offsets;
        MoveMem(slot, &next, 4);
        BE_SWAP32(next);
        growth = 0;
        for (i = 0; i < header.count; ) {
            start = next;
            slot++;
            MoveMem(slot, &next, 4);
            BE_SWAP32(next);
            next += growth;
            if (i != 0 || !header.index_type) {
                new_size = convert(group, offset + start, next - start);
                if (new_size < 0)
                    return 0;
                growth += new_size - (next - start);
                next = start + new_size;
            }
            i++;
            /* the corrected offset of the next entry */
            slot = &glib_at(group, offset)->offsets[i];
            BE_SWAP32(next);
            MoveMem(&next, slot, 4);
            BE_SWAP32(next);
        }
        header.file_size += growth;
    }
    GLIB_HEADER_SWAP(header);
    MoveMem(&header, glib_at(group, offset), sizeof(header));
    GLIB_HEADER_SWAP(header);
    return header.file_size;
}

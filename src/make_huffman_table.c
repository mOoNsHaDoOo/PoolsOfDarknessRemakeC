/* make_huffman_table.c - module m52144 ($52144-$521E6) of the original
 * program.
 *
 * The Huffman decoding table read by HuffmanDecode (docs/RESOURCES.md):
 * 256 symbols followed by 256 code lengths, indexed by the next 8 bits of
 * the input.  A symbol with an n-bit code fills 2^(8-n) consecutive
 * entries.  The last two entries have the length $87 (bit 7: escape to the
 * second table at +$200, whose 256 entries are the plain 8-bit bytes).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include <stdarg.h>

#define HUFF_ENTRIES   256
#define HUFF_ESCAPE    0x87     /* bit 7: next table, 7 bits consumed */

extern __far char MsgMakeTableCount[];      /* $521CE */

/*
 * MakeHuffmanTable   [$52144]
 * Arguments after the table: pairs (int16_t code length, char *symbols with
 * that length), ended by a length 0.  Error if the codes and the two
 * escape entries do not fill the first table exactly.
 */
void MakeHuffmanTable(uint8_t *table, ...)
{
    va_list args;
    int16_t bits, n;
    int16_t count = 0;
    char *symbols;

    va_start(args, table);
    while ((bits = va_arg(args, int16_t)) != 0) {
        for (symbols = va_arg(args, char *); *symbols; symbols++) {
            for (n = 1 << (8 - bits); --n >= 0; ) {
                table[0] = *symbols;
                table[HUFF_ENTRIES] = (uint8_t)bits;
                count++;
                table++;
            }
        }
    }
    va_end(args);
    /* two escape entries (their symbol is left as it was) */
    table[HUFF_ENTRIES] = HUFF_ESCAPE;
    table++;
    count++;
    table[HUFF_ENTRIES] = HUFF_ESCAPE;
    table++;
    count++;
    /* second table: every byte, 8 bits */
    table += HUFF_ENTRIES;
    for (n = 0; n < HUFF_ENTRIES; n++) {
        table[0] = (uint8_t)n;
        table[HUFF_ENTRIES] = 8;
        table++;
    }
    if (count != HUFF_ENTRIES)
        ShowError(MsgMakeTableCount, count);
}

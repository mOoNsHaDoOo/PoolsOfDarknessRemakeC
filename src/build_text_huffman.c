/* build_text_huffman.c - module m521e6 ($521E6-$5227A) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"

/* the characters of the game texts, most frequent first, by code length */
extern __far char HuffSymbols3Bits[];       /* $52220 */
extern __far char HuffSymbols4Bits[];       /* $52223 */
extern __far char HuffSymbols5Bits[];       /* $52225 */
extern __far char HuffSymbols6Bits[];       /* $5222F */
extern __far char HuffSymbols8Bits[];       /* $5223A */

/*
 * BuildTextHuffman   [$521e6]
 * Builds the Huffman table of the game texts in TextHuffmanTable.
 */
void BuildTextHuffman(void)
{
    MakeHuffmanTable((uint8_t *)TextHuffmanTable(),
                     (int16_t)3, HuffSymbols3Bits, (int16_t)4, HuffSymbols4Bits,
                     (int16_t)5, HuffSymbols5Bits, (int16_t)6, HuffSymbols6Bits,
                     (int16_t)8, HuffSymbols8Bits, (int16_t)0);
}

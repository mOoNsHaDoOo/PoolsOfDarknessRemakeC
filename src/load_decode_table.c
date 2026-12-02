/* load_decode_table.c - module m52122 ($52122-$52144) of the original
 * program.  Hand-written from the original machine code; checked by
 * tools/difftest.py. */
#include "pod.h"

#define DISK_GAME  'A'

extern __far char DecodeTableFileName[];    /* $5213A */

/*
 * LoadDecodeTable   [$52122]
 * Reads the decode table file from the game disk (ReadDecodeTable).
 */
void LoadDecodeTable(void)
{
    LoadFromDisk(DISK_GAME, (uint8_t *)DecodeTableFileName, 0, (uint8_t *)ReadDecodeTable);
}

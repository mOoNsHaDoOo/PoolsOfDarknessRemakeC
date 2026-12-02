/* parse_coin_type.c - module m3bdf0 ($3BDF0-$3BE9A) of the original program.
 *
 * Which kind of coin a line of the money menus is about.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D3  3

extern __far char TextGems[];           /* $3BE76 */
extern __far char TextPlatinum[];       /* $3BE7C */
extern __far char TextPlatinum2[];      /* $3BE86, same text (an 'S' line) */
extern __far char TextJewelry[];        /* $3BE90 */


/*
 * ParseCoinType   [$3bdf0]
 * Looks at the first letter of the menu line after the leading spaces
 * (Gems, Jewelry, Platinum; 'S' also means platinum) and copies the name
 * of the coin into name.  For any other letter the original returns what
 * its caller had left in register D3 (sic): this is kept by reading D3.
 */
int8_t ParseCoinType(char *entry, char *name)
{
    int8_t type = (int8_t)__builtin_getreg(REG_D3);     /* sic: undefined */
    uint8_t i;

    for (i = 1; entry[i - 1] == ' '; i++)
        ;
    switch (entry[i - 1]) {
    case 'G':
        type = COIN_GEMS;
        strcpy(name, TextGems);
        break;
    case 'J':
        strcpy(name, TextJewelry);
        type = COIN_JEWELRY;
        break;
    case 'P':
        strcpy(name, TextPlatinum);
        type = COIN_PLATINUM;
        break;
    case 'S':
        strcpy(name, TextPlatinum2);
        type = COIN_PLATINUM;
        break;
    }
    return type;
}

/* mem_pool.c - module m3cfc4 ($3CFC4-$3D3FC) of the original program.
 *
 * Small helpers: the party icon on the overland map, text functions
 * (upper case, substrings, numbers at the end of a text, inserting and
 * deleting characters) and the allocation of fixed-size blocks from a
 * memory pool (one bit per block in a bitmap after the pool header).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in: reads a register (dos.h) */
extern long __builtin_getreg(int);
#define REG_D0  0

extern char TextScratchBuffer[];        /* $74F9E result of SubString */

extern __far char FmtDecimal[];         /* $3D0CC "%d" */
extern __far char MsgNewSizeError[];    /* $3D3BE */
extern __far char MsgOutOfMemory[];     /* $3D3DD */

#define ICON_SIZE        4              /* the party icon on the overland map */
#define OVERLAND_ORIGIN  8000           /* position code of the map's top left */
#define ICON_POS(cell)   (((cell) + 1) * ICON_SIZE + OVERLAND_ORIGIN)
#define PIC_PARTY_ICON   0x1d

/*
 * DrawOverlandParty   [$3cfc4]
 * Saves what is under the party icon on the overland map and draws it.
 */
void DrawOverlandParty(void)
{
    SaveScreenArea(ICON_POS(GameVars->overland_y), ICON_POS(GameVars->overland_x),
                   ICON_SIZE, ICON_SIZE);
    DrawResourcePicture(ICON_POS(GameVars->overland_y), ICON_POS(GameVars->overland_x),
                        0, PIC_PARTY_ICON);
}

/*
 * EraseOverlandParty   [$3d030]
 */
void EraseOverlandParty(void)
{
    RestoreScreenArea(ICON_POS(GameVars->overland_y), ICON_POS(GameVars->overland_x),
                      ICON_SIZE, ICON_SIZE);
}

/*
 * UpcaseChar   [$3d068]
 */
int8_t UpcaseChar(int16_t c)
{
    return (int8_t)ToUpperCase((int8_t)c);
}

/*
 * AbsByte   [$3d07a]
 */
int8_t AbsByte(int16_t value)
{
    int8_t v = (int8_t)value;

    if (v <= 0)
        v = -v;
    return v;
}

/*
 * MinUnsignedWord   [$3d098]
 * The smaller of two unsigned words.  The original returns it in the low
 * word of D0 and leaves the high word as it came in: kept, since the
 * function is declared as returning a long.
 */
int32_t MinUnsignedWord(uint16_t a, uint16_t b)
{
    uint32_t d0 = (uint32_t)__builtin_getreg(REG_D0);
    uint16_t min = (a <= b) ? a : b;

    return (int32_t)((d0 & 0xffff0000UL) | min);
}

/*
 * IntToText   [$3d0b6]
 */
void IntToText(int16_t value, int32_t text)
{
    FormatTo(text, (int32_t)FmtDecimal, value);
}

/*
 * SubString   [$3d0d0]
 * Copies length characters from position start (1-based) into a scratch
 * buffer and returns it.
 */
int32_t SubString(int32_t text, int16_t start, int16_t length)
{
    MoveMem((uint8_t *)(text + start - 1), (uint8_t *)TextScratchBuffer, length);
    TextScratchBuffer[length] = '\0';
    return (int32_t)TextScratchBuffer;
}

/*
 * StrLength   [$3d10a]
 */
int16_t StrLength(int32_t text)
{
    return (int16_t)strlen((char *)text);
}

/*
 * FindStringNoCase   [$3d116]
 * Position (0-based) of the first occurrence of word in text, ignoring
 * case; 0 also when it is not there.
 */
int16_t FindStringNoCase(int32_t word, uint8_t *text)
{
    int16_t pos;

    for (pos = 0; *text != '\0'; text++, pos++) {
        if (IsPrefixNoCase((uint8_t *)word, text))
            return pos;
    }
    return 0;
}

/*
 * ParseTrailingNumberU   [$3d146]
 * The number made by the digits at the end of text, computed in 16 bits;
 * *digits_at receives the position (0-based) of the character before
 * them (0 when the text is all digits).
 */
void ParseTrailingNumberU(char *text, uint32_t *value, uint16_t *digits_at)
{
    char *p;
    uint16_t digits = 0, i;
    uint16_t part;

    *value = 0;
    for (p = (char *)FindCharPtr((uint8_t *)text, '\0') - 1; p >= text; p--) {
        if (!IsDigitChar(*p)) {
            *digits_at = (uint16_t)strlen(text) - digits - 1;
            return;
        }
        part = *p - '0';
        for (i = digits; i != 0; i--)
            part *= 10;
        *value += part;
        digits++;
    }
    *digits_at = 0;
}

/*
 * ParseTrailingNumber   [$3d1d2]
 * The same in 32 bits.
 */
void ParseTrailingNumber(char *text, int32_t *value, uint16_t *digits_at)
{
    char *p;
    uint16_t digits = 0, i;
    int32_t part;

    *value = 0;
    for (p = (char *)FindCharPtr((uint8_t *)text, '\0') - 1; p >= text; p--) {
        if (!IsDigitChar(*p)) {
            *digits_at = (uint16_t)strlen(text) - digits - 1;
            return;
        }
        part = (int16_t)(*p - '0');
        for (i = digits; i != 0; i--)
            part *= 10;
        *value += part;
        digits++;
    }
    *digits_at = 0;
}

/*
 * InsertString   [$3d262]
 * Inserts insert into text before position pos (1-based).
 */
void InsertString(uint8_t *insert, int32_t text, int16_t pos)
{
    int16_t length = (int16_t)strlen((char *)insert);
    uint8_t *at = (uint8_t *)(text + pos - 1);

    MoveMem(at, at + length, (int16_t)strlen((char *)at) + 1);
    MoveMem(insert, at, length);
}

/*
 * DeleteChars   [$3d2ae]
 * Removes count characters of text from position pos (1-based).
 */
void DeleteChars(uint8_t *text, int16_t pos, int16_t count)
{
    MoveMem(text + pos + count - 1, text + pos - 1,
            (int16_t)strlen((char *)(text + pos + count - 1)) + 1);
}

/*
 * PoolAlloc   [$3d302]
 * Takes the first free block of the pool (*block = NULL when the pool is
 * full); a block bigger than the pool's is refused with a message.
 */
void PoolAlloc(void *block, int16_t size, void *pool_ptr)
{
    struct MemPool *pool = (struct MemPool *)pool_ptr;
    uint8_t index = 0, bits, bit;
    int16_t slot;

    if (size > pool->block_size) {
        ShowError((int32_t)MsgNewSizeError, size, pool->block_size);
        return;
    }
    /* the first byte of the bitmap with a free block */
    while ((bits = pool->used[index]) == 0xff && (int16_t)index < pool->blocks - 1)
        index++;
    for (bit = 0; bit < 8 && (bits & (1 << bit)); bit++)
        ;
    slot = index * 8 + bit;
    if (slot >= pool->blocks) {
        ShowError((int32_t)MsgOutOfMemory, slot + 1, pool->blocks);
        *(uint8_t **)block = NULL;
        return;
    }
    pool->used[index] |= 1 << bit;
    *(uint8_t **)block = pool->base + (int16_t)(slot * pool->block_size);
}

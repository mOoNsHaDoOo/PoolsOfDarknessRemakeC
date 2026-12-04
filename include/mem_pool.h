/* mem_pool.h - module m3cfc4 ($3CFC4-$3D3FC): overland party icon, text
 * helpers, memory pools.
 * Hand-written interface of src/mem_pool.c. */
#ifndef POD_MEM_POOL_H
#define POD_MEM_POOL_H

#include "pod_shared.h"


void DrawOverlandParty(void);
void EraseOverlandParty(void);
int8_t UpcaseChar(int16_t c);
int8_t AbsByte(int16_t value);
int32_t MinUnsignedWord(uint16_t a, uint16_t b);
void IntToText(int16_t value, char *text);
char *SubString(char *text, int16_t start, int16_t length);
int16_t StrLength(char *text);
int16_t FindStringNoCase(char *word, char *text);
void ParseTrailingNumberU(char *text, uint32_t *value, uint16_t *digits_at);
void ParseTrailingNumber(char *text, int32_t *value, uint16_t *digits_at);
void InsertString(char *insert, char *text, int16_t pos);
void DeleteChars(char *text, int16_t pos, int16_t count);
void PoolAlloc(void *block, int16_t size, struct MemPool *pool);

#endif

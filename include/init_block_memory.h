/* init_block_memory.h - module m50c20 ($50C20-$50D3A): the memory area of
 * the resources.
 * Hand-written interface of src/init_block_memory.c. */
#ifndef POD_INIT_BLOCK_MEMORY_H
#define POD_INIT_BLOCK_MEMORY_H

int32_t MinLong(int32_t a, int32_t b);
int32_t MaxLong(int32_t a, int32_t b);
void InitBlockMemory(int16_t min_kb, int16_t max_kb);

#endif

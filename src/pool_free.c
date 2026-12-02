/* pool_free.c - module m3d3fc ($3D3FC-$3D4BE) of the original program.
 *
 * Giving a block back to its memory pool (see PoolAlloc in mem_pool.c).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"

extern __far char MsgDisposeSizeError[]; /* $3D484 */
extern __far char MsgDisposeRangeError[]; /* $3D4A0 */

/*
 * PoolFree   [$3d3fc]
 * Marks the block at address block as free; a block too big for the pool
 * or outside it is refused with a message.
 */
void PoolFree(int32_t block, int16_t size, void *pool_ptr)
{
    struct MemPool *pool = (struct MemPool *)pool_ptr;
    int16_t slot;
    uint8_t index, bit;

    if (size > pool->block_size) {
        ShowError((int32_t)MsgDisposeSizeError, size, pool->block_size);
        return;
    }
    slot = (int16_t)((block - (int32_t)pool->base) / (int32_t)pool->block_size);
    if (slot < 0 || slot >= pool->blocks) {
        ShowError((int32_t)MsgDisposeRangeError, slot + 1, pool->blocks);
        return;
    }
    index = (uint8_t)(slot >> 3);
    bit = (uint8_t)(slot - index * 8);
    pool->used[index] &= ~(1 << bit);
}

/* pool_free.h - module m3d3fc ($3D3FC-$3D4BE): freeing a pool block.
 * Hand-written interface of src/pool_free.c. */
#ifndef POD_POOL_FREE_H
#define POD_POOL_FREE_H

#include "pod_shared.h"

void PoolFree(void *block, int16_t size, struct MemPool *pool);

#endif

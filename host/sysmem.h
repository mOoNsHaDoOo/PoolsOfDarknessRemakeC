/* sysmem.h - the system calls behind host/memory.c, one file per system
 * family in host/sysmem.c.  This header and sysmem.c use only standard and
 * system headers: <windows.h> cannot be mixed with the names of the game
 * (pod.h). */
#ifndef POD_SYSMEM_H
#define POD_SYSMEM_H

#include <stddef.h>
#include <stdint.h>

/* the executable image: from its first byte to the end of its data */
void HostSysImageRange(uintptr_t *start, uintptr_t *end);
/* `size' bytes of memory read-write and cleared at `where' (a multiple of
 * 64 KB), or NULL if that place is not free; where the system only takes
 * the address as a hint (macOS) the block may be elsewhere: the caller
 * checks it */
void *HostSysReserve(uintptr_t where, size_t size);
void HostSysRelease(void *p, size_t size);

#endif

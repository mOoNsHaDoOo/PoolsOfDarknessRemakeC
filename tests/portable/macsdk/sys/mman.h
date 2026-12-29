/* stand-in (tests/portable/macsdk/README); the values of macOS */
#ifndef STANDIN_SYS_MMAN_H
#define STANDIN_SYS_MMAN_H
#include <sys/types.h>
__BEGIN_DECLS
#define PROT_NONE  0x00
#define PROT_READ  0x01
#define PROT_WRITE 0x02
#define PROT_EXEC  0x04
#define MAP_SHARED    0x0001
#define MAP_PRIVATE   0x0002
#define MAP_FIXED     0x0010
#define MAP_NORESERVE 0x0040
#define MAP_ANON      0x1000
#define MAP_ANONYMOUS MAP_ANON
#define MAP_JIT       0x0800
#define MAP_FAILED ((void *)-1)
void *mmap(void *, size_t, int, int, int, off_t);
int munmap(void *, size_t);
int mprotect(void *, size_t, int);
__END_DECLS
#endif

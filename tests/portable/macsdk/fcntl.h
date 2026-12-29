/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_FCNTL_H
#define STANDIN_FCNTL_H
#include <sys/types.h>
__BEGIN_DECLS
#define O_RDONLY 0x0000
#define O_WRONLY 0x0001
#define O_RDWR   0x0002
#define O_APPEND 0x0008
#define O_CREAT  0x0200
#define O_TRUNC  0x0400
#define O_EXCL   0x0800
int open(const char *, int, ...);
int creat(const char *, mode_t);
int fcntl(int, int, ...);
__END_DECLS
#endif

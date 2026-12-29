/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_ERRNO_H
#define STANDIN_ERRNO_H
#include <sys/cdefs.h>
__BEGIN_DECLS
extern int *__error(void);
#define errno (*__error())
#define ENOENT 2
#define EINTR 4
#define EIO 5
#define EACCES 13
#define EEXIST 17
#define ENOTDIR 20
#define EISDIR 21
#define EINVAL 22
#define ENOSPC 28
#define ERANGE 34
#define ENOTEMPTY 66
__END_DECLS
#endif

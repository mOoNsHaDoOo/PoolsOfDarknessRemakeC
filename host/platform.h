/* platform.h - the few differences between the systems the host build runs
 * on (docs/PORTING.md, phase 6): Linux, macOS and 64-bit Windows (mingw-w64).
 * Everything else in host/ is plain C, POSIX calls that mingw also has
 * (open, read, stat, opendir, ...) and SDL2.
 *
 * On Windows `long' has 32 bits (LLP64): host/ prints sizes and addresses
 * through explicit casts, never relies on the width of a long, and the
 * LONG/ULONG of the game are int32_t/uint32_t on every host (pod_types.h). */
#ifndef POD_HOST_PLATFORM_H
#define POD_HOST_PLATFORM_H

#include <fcntl.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>
#include <direct.h>
/* mkdir has no mode */
#define HOST_MKDIR(path)  mkdir(path)
/* a path may use both separators (POD_DATA=Z:\home\...) */
#define HOST_IS_SEP(c)    ((c) == '/' || (c) == '\\')
#ifndef W_OK
#define W_OK 2
#endif
#else
#include <unistd.h>
#define HOST_MKDIR(path)  mkdir(path, 0755)
#define HOST_IS_SEP(c)    ((c) == '/')
#endif

/* files are opened in binary mode everywhere (no CR/LF translation) */
#ifndef O_BINARY
#define O_BINARY 0
#endif

#endif

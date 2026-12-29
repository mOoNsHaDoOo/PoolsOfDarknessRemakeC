/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_SYS_TYPES_H
#define STANDIN_SYS_TYPES_H
#include <sys/cdefs.h>
#include <stddef.h>
#include <stdint.h>
typedef long ssize_t;
typedef long long off_t;
typedef unsigned short mode_t;
typedef int pid_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef long time_t;
typedef long clock_t;
typedef int32_t dev_t;
typedef uint64_t ino_t;
typedef uint16_t nlink_t;
typedef int64_t blkcnt_t;
typedef int32_t blksize_t;
typedef int32_t useconds_t;
#endif

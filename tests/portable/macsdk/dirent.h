/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_DIRENT_H
#define STANDIN_DIRENT_H
#include <sys/types.h>
__BEGIN_DECLS
struct dirent {
    ino_t d_ino;
    uint64_t d_seekoff;
    uint16_t d_reclen;
    uint16_t d_namlen;
    uint8_t d_type;
    char d_name[1024];
};
#define DT_UNKNOWN 0
#define DT_DIR 4
#define DT_REG 8
typedef struct __standin_dir DIR;
DIR *opendir(const char *) __DARWIN_INODE64(opendir);
struct dirent *readdir(DIR *) __DARWIN_INODE64(readdir);
int closedir(DIR *);
void rewinddir(DIR *) __DARWIN_INODE64(rewinddir);
__END_DECLS
#endif

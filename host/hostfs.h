/* hostfs.h - the files of the host system with UTF-8 names (docs/PORTING.md,
 * phase 7).
 *
 * Every path of the host layer is UTF-8 text: POD_DATA, --data, the folder
 * of the program (SDL_GetBasePath) and the names read from the folders.
 * On Linux and macOS these are the POSIX calls themselves; on Windows the
 * names are converted to UTF-16 and the wide calls are used (_wopen,
 * _wstat64, _wopendir, ...), so that a folder named with accented or other
 * non-ASCII letters works whatever the code page of the system.
 * host/hostfs.c includes only system headers (<windows.h> cannot be mixed
 * with the names of the game). */
#ifndef POD_HOST_FS_H
#define POD_HOST_FS_H

#include <stdint.h>
#include <stdio.h>

int HostFsOpen(const char *path, int flags, int mode);  /* open(): flags of <fcntl.h> */
/* 0 if the path exists; *is_dir and *size (either may be NULL) are filled */
int HostFsStat(const char *path, int *is_dir, int64_t *size);
int HostFsUnlink(const char *path);                     /* 0 on success */
int HostFsMkdir(const char *path);                      /* 0 on success (errno as mkdir) */
int HostFsWritable(const char *path);                   /* access(path, W_OK) == 0 */
FILE *HostFsFopen(const char *path, const char *mode);
/* getenv, the value as UTF-8 (on Windows from the wide environment, in a
 * copy that is never freed: read it once) */
const char *HostFsGetenv(const char *name);

/* the names of a folder, "." and ".." left out */
struct HostFsDir;
struct HostFsDir *HostFsOpenDir(const char *path);
const char *HostFsReadDir(struct HostFsDir *dir);       /* NULL at the end */
void HostFsCloseDir(struct HostFsDir *dir);

#endif

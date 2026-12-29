/* hostfs.c - the files of the host system with UTF-8 names (host/hostfs.h,
 * docs/PORTING.md, phase 7).  Only system headers here. */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "hostfs.h"

#ifdef _WIN32
#include <io.h>
#include <direct.h>
#include <wchar.h>
#include <windows.h>

/* UTF-8 -> UTF-16, NULL if the text is not valid UTF-8 (free the result) */
static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    wchar_t *w;

    if (n <= 0)
        return NULL;
    w = malloc((size_t)n * sizeof(wchar_t));
    if (w != NULL && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, w, n) <= 0) {
        free(w);
        w = NULL;
    }
    return w;
}

/* UTF-16 -> UTF-8 into out (size bytes); 0 if it does not fit */
static int narrow(const wchar_t *w, char *out, int size)
{
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, size, NULL, NULL) > 0;
}

int HostFsOpen(const char *path, int flags, int mode)
{
    wchar_t *w = wide(path);
    int fd;

    if (w == NULL) {
        errno = ENOENT;
        return -1;
    }
    fd = _wopen(w, flags, mode);
    free(w);
    return fd;
}

int HostFsStat(const char *path, int *is_dir, int64_t *size)
{
    wchar_t *w = wide(path);
    struct _stat64 st;
    int r;

    if (w == NULL)
        return -1;
    r = _wstat64(w, &st);
    free(w);
    if (r != 0)
        return -1;
    if (is_dir != NULL)
        *is_dir = (st.st_mode & _S_IFDIR) != 0;
    if (size != NULL)
        *size = (int64_t)st.st_size;
    return 0;
}

int HostFsUnlink(const char *path)
{
    wchar_t *w = wide(path);
    int r = w != NULL ? _wunlink(w) : -1;

    free(w);
    return r;
}

int HostFsMkdir(const char *path)
{
    wchar_t *w = wide(path);
    int r;

    if (w == NULL) {
        errno = ENOENT;
        return -1;
    }
    r = _wmkdir(w);
    free(w);
    return r;
}

int HostFsWritable(const char *path)
{
    wchar_t *w = wide(path);
    int r = w != NULL && _waccess(w, 2) == 0;

    free(w);
    return r;
}

FILE *HostFsFopen(const char *path, const char *mode)
{
    wchar_t *w = wide(path), *m = wide(mode);
    FILE *f = w != NULL && m != NULL ? _wfopen(w, m) : NULL;

    free(w);
    free(m);
    return f;
}

const char *HostFsGetenv(const char *name)
{
    wchar_t *wname = wide(name), *value;
    char *out = NULL;
    int n;

    if (wname == NULL)
        return NULL;
    value = _wgetenv(wname);
    free(wname);
    if (value == NULL)
        return NULL;
    n = WideCharToMultiByte(CP_UTF8, 0, value, -1, NULL, 0, NULL, NULL);
    if (n > 0 && (out = malloc((size_t)n)) != NULL && !narrow(value, out, n)) {
        free(out);
        out = NULL;
    }
    return out;
}

struct HostFsDir {
    _WDIR *dir;
    char name[MAX_PATH * 4];
};

struct HostFsDir *HostFsOpenDir(const char *path)
{
    wchar_t *w = wide(path);
    struct HostFsDir *d;

    if (w == NULL)
        return NULL;
    d = malloc(sizeof(*d));
    if (d != NULL && (d->dir = _wopendir(w)) == NULL) {
        free(d);
        d = NULL;
    }
    free(w);
    return d;
}

const char *HostFsReadDir(struct HostFsDir *d)
{
    struct _wdirent *e;

    while ((e = _wreaddir(d->dir)) != NULL) {
        if (wcscmp(e->d_name, L".") == 0 || wcscmp(e->d_name, L"..") == 0)
            continue;
        if (narrow(e->d_name, d->name, (int)sizeof(d->name)))
            return d->name;
    }
    return NULL;
}

void HostFsCloseDir(struct HostFsDir *d)
{
    _wclosedir(d->dir);
    free(d);
}

#else /* POSIX: the names are passed as they are */
#include <unistd.h>

int HostFsOpen(const char *path, int flags, int mode)
{
    return open(path, flags, mode);
}

int HostFsStat(const char *path, int *is_dir, int64_t *size)
{
    struct stat st;

    if (stat(path, &st) != 0)
        return -1;
    if (is_dir != NULL)
        *is_dir = S_ISDIR(st.st_mode);
    if (size != NULL)
        *size = (int64_t)st.st_size;
    return 0;
}

int HostFsUnlink(const char *path)
{
    return unlink(path);
}

int HostFsMkdir(const char *path)
{
    return mkdir(path, 0755);
}

int HostFsWritable(const char *path)
{
    return access(path, W_OK) == 0;
}

FILE *HostFsFopen(const char *path, const char *mode)
{
    return fopen(path, mode);
}

const char *HostFsGetenv(const char *name)
{
    return getenv(name);
}

struct HostFsDir {
    DIR *dir;
};

struct HostFsDir *HostFsOpenDir(const char *path)
{
    struct HostFsDir *d = malloc(sizeof(*d));

    if (d != NULL && (d->dir = opendir(path)) == NULL) {
        free(d);
        d = NULL;
    }
    return d;
}

const char *HostFsReadDir(struct HostFsDir *d)
{
    struct dirent *e;

    while ((e = readdir(d->dir)) != NULL)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
            return e->d_name;
    return NULL;
}

void HostFsCloseDir(struct HostFsDir *d)
{
    closedir(d->dir);
    free(d);
}
#endif

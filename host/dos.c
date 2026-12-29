/* dos.c - dos.library on the host: the files of the game in the folder
 * POD_DATA (docs/PORTING.md).
 *
 * An AmigaDOS name "VOLUME:dir/file" is looked up in POD_DATA without
 * regard to case: a volume that is a folder there (DISK1:, SAVE:, ...)
 * is that folder, any other (DF0:, SYS:, ...) is POD_DATA itself.
 * File handles and locks are BCPL pointers (BPTR, int32_t in the game):
 * on the host small numbers that HostBaddr turns back into the host
 * object.  The records of the files are read and written as they are
 * (big-endian): their conversion is phase 3.
 * Phase 6: the same code on Windows (host/platform.h): files in binary
 * mode, POD_DATA may use "\\" as separator, the listing of ExNext is made
 * here (no scandir).
 * Phase 7: every path is UTF-8 and goes through host/hostfs.c (the wide
 * calls on Windows: folders with accented names).
 */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "platform.h"
#include "hostfs.h"
#include "host.h"
#include "pod_amiga.h"
#include "dir_paths.h"

#define MODE_READWRITE   1004
#define ID_VALIDATED     82
#define ID_WRITE_PROTECTED 80
#define ERROR_OBJECT_NOT_FOUND 205
#define MAX_BPTR         256

/* ---- BCPL pointers */

static void *bptr_table[MAX_BPTR];

int32_t HostBptr(void *object)
{
    int32_t i;

    for (i = 1; i < MAX_BPTR; i++) {
        if (bptr_table[i] == NULL) {
            bptr_table[i] = object;
            return i;
        }
    }
    HostFatal("too many BCPL pointers");
    return 0;
}

void HostBptrFree(int32_t bptr)
{
    if (bptr > 0 && bptr < MAX_BPTR)
        bptr_table[bptr] = NULL;
}

void *HostBaddr(int32_t bptr)
{
    if (bptr > 0 && bptr < MAX_BPTR)
        return bptr_table[bptr];
    if (bptr != 0)
        HOST_TRACE("BADDR(%ld): not a BCPL pointer of the host", (long)bptr);
    return NULL;
}

/* ---- names */

/* the last separator of a path (see HOST_IS_SEP), or NULL */
static char *last_sep(const char *path)
{
    const char *p, *sep = NULL;

    for (p = path; *p != '\0'; p++)
        if (HOST_IS_SEP(*p))
            sep = p;
    return (char *)sep;
}

/* the entry of `dir' whose name is `name' without regard to case */
static int find_entry(const char *dir, const char *name, char *out, size_t size)
{
    struct HostFsDir *d = HostFsOpenDir(dir);
    const char *e;
    int found = 0;

    if (d == NULL)
        return 0;
    while ((e = HostFsReadDir(d)) != NULL) {
        if (strcasecmp(e, name) == 0) {
            snprintf(out, size, "%s", e);
            found = 1;
            break;
        }
    }
    HostFsCloseDir(d);
    return found;
}

int HostPath(const char *amiga_name, char *out, size_t size, int must_exist)
{
    char path[1024], part[256], real[256];
    const char *p = amiga_name, *colon = strchr(amiga_name, ':'), *slash;
    size_t len;

    snprintf(path, sizeof(path), "%s", HostDataDir);
    if (colon != NULL) {
        len = (size_t)(colon - amiga_name);
        if (len > 0 && len < sizeof(part)) {
            memcpy(part, amiga_name, len);
            part[len] = '\0';
            if (find_entry(path, part, real, sizeof(real)))
                snprintf(path + strlen(path), sizeof(path) - strlen(path), "/%s", real);
        }
        p = colon + 1;
    }
    while (*p != '\0') {
        slash = strchr(p, '/');
        len = slash != NULL ? (size_t)(slash - p) : strlen(p);
        if (len >= sizeof(part))
            return 0;
        memcpy(part, p, len);
        part[len] = '\0';
        if (len == 0) {                         /* "/" alone: the parent */
            char *up = last_sep(path);
            if (up != NULL && up != path)
                *up = '\0';
        } else if (find_entry(path, part, real, sizeof(real))) {
            snprintf(path + strlen(path), sizeof(path) - strlen(path), "/%s", real);
        } else {
            if (must_exist || slash != NULL)
                return 0;
            snprintf(path + strlen(path), sizeof(path) - strlen(path), "/%s", part);
        }
        p += len;
        if (*p == '/')
            p++;
    }
    if (strlen(path) >= size)
        return 0;
    strcpy(out, path);
    return 1;
}

/* ---- the data folder (phase 7, host/main.c) */

/* the path of the entry `name' of `dir' (found without regard to case) */
int HostDataEntry(const char *dir, const char *name, char *out, size_t size)
{
    char real[256];

    if (!find_entry(dir, name, real, sizeof(real)))
        return 0;
    return snprintf(out, size, "%s/%s", dir, real) < (int)size;
}

int HostIsDir(const char *path)
{
    int is_dir = 0;

    return HostFsStat(path, &is_dir, NULL) == 0 && is_dir;
}

/* a file can be made in the folder (a file written and deleted: access()
 * does not see read-only media nor, on Windows, the permissions) */
int HostDirWritable(const char *dir)
{
    char path[1100];
    int fd;

    snprintf(path, sizeof(path), "%s/pod_write_test.tmp", dir);
    fd = HostFsOpen(path, O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0644);
    if (fd < 0)
        return 0;
    close(fd);
    HostFsUnlink(path);
    return 1;
}

int HostMakeDir(const char *path)
{
    return HostFsMkdir(path) == 0;
}

/* ---- files */

struct HostFile {
    int fd;
    char name[64];
};

static struct HostFile std_files[2] = { { 0, "stdin" }, { 1, "stdout" } };
static int32_t std_handles[2];
static int32_t io_error;

static struct HostFile *file_of(int32_t file)
{
    return HostBaddr(file);
}

int32_t Open(char *name, int32_t accessMode)
{
    char path[1024];
    struct HostFile *f;
    int fd = -1;

    if (HostPath(name, path, sizeof(path), accessMode != MODE_NEWFILE)) {
        if (accessMode == MODE_NEWFILE) {
            fd = HostFsOpen(path, O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0644);
        } else {
            fd = HostFsOpen(path, O_RDWR | O_BINARY, 0);
            if (fd < 0)
                fd = HostFsOpen(path, O_RDONLY | O_BINARY, 0);
        }
    }
    if (fd < 0) {
        io_error = ERROR_OBJECT_NOT_FOUND;
        HOST_TRACE("Open(\"%s\", %ld) = 0", name, (long)accessMode);
        return 0;
    }
    f = HostAlloc(sizeof(*f));
    f->fd = fd;
    snprintf(f->name, sizeof(f->name), "%s", name);
    HOST_TRACE("Open(\"%s\", %ld) = %s", name, (long)accessMode, path);
    return HostBptr(f);
}

int32_t Close(int32_t file)
{
    struct HostFile *f = file_of(file);

    HOST_TRACE("Close(%ld)", (long)file);
    if (f == NULL || f == &std_files[0] || f == &std_files[1])
        return 1;
    close(f->fd);
    HostFree(f);
    HostBptrFree(file);
    return 1;
}

int32_t Read(int32_t file, void *buffer, int32_t length)
{
    struct HostFile *f = file_of(file);
    ssize_t n;

    if (f == NULL || length < 0)
        return -1;
    n = read(f->fd, buffer, (size_t)length);
    HOST_TRACE("Read(%s, %p, %ld) = %ld", f->name, buffer, (long)length, (long)n);
    return (int32_t)n;
}

int32_t Write(int32_t file, void *buffer, int32_t length)
{
    struct HostFile *f = file_of(file);
    ssize_t n;

    if (f == NULL || length < 0)
        return -1;
    n = write(f->fd, buffer, (size_t)length);
    HOST_TRACE("Write(%s, %p, %ld) = %ld", f->name, buffer, (long)length, (long)n);
    return (int32_t)n;
}

/* returns the old position, -1 on an error */
int32_t Seek(int32_t file, int32_t position, int32_t offset)
{
    struct HostFile *f = file_of(file);
    off_t old, to;
    int whence = offset == OFFSET_BEGINNING ? SEEK_SET :
                 offset == OFFSET_END ? SEEK_END : SEEK_CUR;

    if (f == NULL)
        return -1;
    old = lseek(f->fd, 0, SEEK_CUR);
    to = lseek(f->fd, position, whence);
    HOST_TRACE("Seek(%s, %ld, %ld) = %ld", f->name, (long)position, (long)offset,
               (long)(to < 0 ? -1 : old));
    return to < 0 ? -1 : (int32_t)old;
}

int32_t Input(void)
{
    if (std_handles[0] == 0)
        std_handles[0] = HostBptr(&std_files[0]);
    return std_handles[0];
}

int32_t Output(void)
{
    if (std_handles[1] == 0)
        std_handles[1] = HostBptr(&std_files[1]);
    return std_handles[1];
}

int32_t IoErr(void)
{
    return io_error;
}

int32_t DeleteFile(char *name)
{
    char path[1024];
    int ok = HostPath(name, path, sizeof(path), 1) && HostFsUnlink(path) == 0;

    HOST_TRACE("DeleteFile(\"%s\") = %d", name, ok);
    return ok;
}

/* ---- locks */

struct HostLock {
    char path[1024];
    char **entries;                     /* ExNext: the names, in order */
    int entry_count, entry_next;
};

/* The order of ExNext (phase 5): readdir gives the order of the host file
 * system, which is arbitrary and differs from machine to machine.  The
 * directory hard drive of FS-UAE, the reference of the comparisons, gives
 * the names in reverse alphabetical order (seen with the lists of
 * characters, docs/PORTING.md): the host does the same.  (On a real
 * AmigaDOS disk the order is the one of the hash table.) */
static int reverse_name_order(const void *a, const void *b)
{
    return strcasecmp(*(char *const *)b, *(char *const *)a);
}

/* the names of the folder, hidden ones (".") left out, in that order
 * (scandir would do, but Windows has none) */
static void list_entries(struct HostLock *l)
{
    struct HostFsDir *d = HostFsOpenDir(l->path);
    const char *e;
    int room = 0;
    char **grown;

    l->entries = NULL;
    l->entry_count = l->entry_next = 0;
    if (d == NULL)
        return;
    while ((e = HostFsReadDir(d)) != NULL) {
        if (e[0] == '.')
            continue;
        if (l->entry_count == room) {
            room = room != 0 ? room * 2 : 32;
            grown = realloc(l->entries, (size_t)room * sizeof(char *));
            if (grown == NULL)
                break;
            l->entries = grown;
        }
        l->entries[l->entry_count] = strdup(e);
        if (l->entries[l->entry_count] == NULL)
            break;
        l->entry_count++;
    }
    HostFsCloseDir(d);
    if (l->entry_count > 1)
        qsort(l->entries, (size_t)l->entry_count, sizeof(char *), reverse_name_order);
}

static void free_entries(struct HostLock *l)
{
    int i;

    for (i = 0; i < l->entry_count; i++)
        free(l->entries[i]);
    free(l->entries);
    l->entries = NULL;
    l->entry_count = l->entry_next = 0;
}

static int32_t new_lock(const char *path)
{
    struct HostLock *l = HostAlloc(sizeof(*l));

    snprintf(l->path, sizeof(l->path), "%s", path);
    return HostBptr(l);
}

int32_t Lock(char *name, int32_t type)
{
    char path[1024];
    int32_t lock = 0;

    if (HostPath(name, path, sizeof(path), 1) && HostFsStat(path, NULL, NULL) == 0)
        lock = new_lock(path);
    HOST_TRACE("Lock(\"%s\", %ld) = %ld", name, (long)type, (long)lock);
    return lock;
}

void UnLock(int32_t lock)
{
    struct HostLock *l = HostBaddr(lock);

    HOST_TRACE("UnLock(%ld)", (long)lock);
    if (l == NULL)
        return;
    free_entries(l);
    HostFree(l);
    HostBptrFree(lock);
}

static void fill_info(struct PodFileInfoBlock *fib, const char *path, const char *name)
{
    int64_t size = 0;
    int is_dir = 0;

    if (HostFsStat(path, &is_dir, &size) != 0)
        is_dir = 0;

    memset(fib, 0, sizeof(*fib));
    snprintf(fib->file_name, sizeof(fib->file_name), "%s", name);
    fib->dir_entry_type = is_dir ? 2 : -3;
    fib->entry_type = fib->dir_entry_type;
    fib->size = is_dir ? 0 : (int32_t)size;
    fib->num_blocks = (fib->size + 511) / 512;
}

int32_t Examine(int32_t lock, void *fileInfoBlock)
{
    struct HostLock *l = HostBaddr(lock);
    const char *name;

    HOST_TRACE("Examine(%ld)", (long)lock);
    if (l == NULL)
        return 0;
    name = last_sep(l->path);
    fill_info(fileInfoBlock, l->path, name != NULL ? name + 1 : l->path);
    free_entries(l);
    list_entries(l);
    return 1;
}

int32_t ExNext(int32_t lock, void *fileInfoBlock)
{
    struct HostLock *l = HostBaddr(lock);
    const char *e = NULL;
    char path[1300];

    if (l == NULL)
        return 0;
    if (l->entry_next < l->entry_count)
        e = l->entries[l->entry_next++];
    HOST_TRACE("ExNext(%ld) = %s", (long)lock, e != NULL ? e : "(end)");
    if (e == NULL) {
        io_error = 232;                 /* ERROR_NO_MORE_ENTRIES */
        return 0;
    }
    snprintf(path, sizeof(path), "%s/%s", l->path, e);
    fill_info(fileInfoBlock, path, e);
    return 1;
}

int32_t Info(int32_t lock, void *parameterBlock)
{
    struct DiskInfoData *info = parameterBlock;
    struct HostLock *l = HostBaddr(lock);

    HOST_TRACE("Info(%ld)", (long)lock);
    if (l == NULL)
        return 0;
    memset(info, 0, sizeof(*info));
    info->disk_state = HostFsWritable(l->path) ? ID_VALIDATED : ID_WRITE_PROTECTED;
    info->num_blocks = 1760;
    info->bytes_per_block = 512;
    return 1;
}

int32_t ParentDir(int32_t lock)
{
    struct HostLock *l = HostBaddr(lock);
    char path[1024];
    char *up;

    if (l == NULL || strcmp(l->path, HostDataDir) == 0)
        return 0;
    snprintf(path, sizeof(path), "%s", l->path);
    up = last_sep(path);
    if (up == NULL || up == path)
        return 0;
    *up = '\0';
    return new_lock(path);
}

int32_t CreateDir(char *name)
{
    char path[1024];

    HOST_TRACE("CreateDir(\"%s\")", name);
    if (!HostPath(name, path, sizeof(path), 0) || (HostFsMkdir(path) != 0 && errno != EEXIST))
        return 0;
    return new_lock(path);
}

/* ---- the device list of dos (struct DosInfo, read by IsVolumeMounted and
 * VolumeDeviceName in src/dir_paths.c): what an Amiga with the game
 * installed on its hard disk would have.  DF0: holds a disk named after
 * POD_DATA (the name HostPath gives to any volume that is not a folder),
 * DF1: is an empty drive (TryLoadFile does not try it), each folder of
 * POD_DATA is a volume (DISK1:, DISK2:, DISK3:, SAVE:, ...) in a hard disk
 * partition of its own (DH0:, DH1:, ...), and SYS: is assigned to DF0:.
 * The handler of a drive and of the volume in it is the same "task": here
 * a number. */

#define DLT_DEVICE       0
#define DLT_DIRECTORY    1
#define DLT_VOLUME       2
#define MAX_VOLUMES      32

static struct PodDosListEntry *dos_list_last;
static struct PodDosInfo *dos_info;

static void dos_list_add(const char *name, int32_t type, int32_t task)
{
    struct PodDosListEntry *e = HostAlloc(sizeof(*e));
    size_t len = strlen(name);
    struct PodBString *b;

    if (len > 30)
        len = 30;
    b = HostAlloc(sizeof(*b) + len + 1);    /* cleared: the text ends with a zero */
    b->length = (uint8_t)len;
    memcpy(b->text, name, len);
    e->type = type;
    e->task = task;
    e->name = HostBptr(b);
    if (dos_list_last == NULL)
        dos_info->dev_info = HostBptr(e);
    else
        dos_list_last->next = HostBptr(e);
    dos_list_last = e;
    HOST_TRACE("dos list: %s %s (handler %ld)", name,
               type == DLT_DEVICE ? "device" : type == DLT_VOLUME ? "volume" : "assign",
               (long)task);
}

void HostDosListInit(void *info)
{
    struct HostFsDir *d = HostFsOpenDir(HostDataDir);
    const char *e;
    int is_dir;
    char path[1300], device[16];
    const char *base = last_sep(HostDataDir);
    int32_t task = 3;
    int n = 0;

    dos_info = info;
    dos_list_add("DF0", DLT_DEVICE, 1);
    dos_list_add(base != NULL && base[1] != '\0' ? base + 1 : HostDataDir, DLT_VOLUME, 1);
    dos_list_add("DF1", DLT_DEVICE, 2);
    dos_list_add("SYS", DLT_DIRECTORY, 1);
    while (d != NULL && (e = HostFsReadDir(d)) != NULL && n < MAX_VOLUMES) {
        if (e[0] == '.')
            continue;
        snprintf(path, sizeof(path), "%s/%s", HostDataDir, e);
        if (HostFsStat(path, &is_dir, NULL) != 0 || !is_dir)
            continue;
        snprintf(device, sizeof(device), "DH%d", n++);
        dos_list_add(device, DLT_DEVICE, task);
        dos_list_add(e, DLT_VOLUME, task);
        task++;
    }
    if (d != NULL)
        HostFsCloseDir(d);
}

int32_t CurrentDir(int32_t lock)
{
    HOST_TRACE("CurrentDir(%ld)", (long)lock);
    return 0;
}

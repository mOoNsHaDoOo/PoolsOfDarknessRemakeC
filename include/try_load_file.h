/* try_load_file.h - module m4f84c ($4F84C-$4FA6A): opening a file on a
 * disk of the game, trying the drives.
 * Hand-written interface of src/try_load_file.c. */
#ifndef POD_TRY_LOAD_FILE_H
#define POD_TRY_LOAD_FILE_H

/* TryLoadFile / LoadFromDisk modes */
#define FILE_READ      0    /* open an existing file */
#define FILE_REWRITE   1    /* open an existing file, then replace it */
#define FILE_DELETE    3    /* open an existing file, then delete it */
#define FILE_CREATE    4    /* create a new file */

/* disks (letters) of TryLoadFile / LoadFromDisk (also the "groups" of
 * SetPictureGroup / SetLoadGroup) */
#define DISK_1         '1'  /* the game disk with the files */
#define DISK_2         '2'  /* pictures, monsters, wall sets */
#define DISK_3         '3'  /* area maps, screen frames; asked for as the save disk */
#define DISK_SAVE      'S'  /* disk of the saved games */

/* DriveOfDisk: one slot per disk */
#define SAVE_DISK_SLOT 4
#define MAX_DRIVE      2    /* last drive tried */

/* callback: int8_t callback(int16_t file, uint8_t *path), non zero when done */
int8_t TryLoadFile(int16_t disk, char *name, int16_t mode, FileCallback callback);

#endif

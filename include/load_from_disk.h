/* load_from_disk.h - module m4fa6e ($4FA6E-$4FB90): opening a file on a
 * disk of the game, asking for the disk until it is found.
 * Hand-written interface of src/load_from_disk.c. */
#ifndef POD_LOAD_FROM_DISK_H
#define POD_LOAD_FROM_DISK_H

void LoadFromDisk(int16_t disk, uint8_t *name, int16_t mode, uint8_t *callback);

#endif

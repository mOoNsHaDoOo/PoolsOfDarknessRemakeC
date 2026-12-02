/* build_disk_path.h - module m4f784 ($4F784-$4F84C): path of a file on a
 * disk of the game.
 * Hand-written interface of src/build_disk_path.c. */
#ifndef POD_BUILD_DISK_PATH_H
#define POD_BUILD_DISK_PATH_H

int32_t ReadFileToEnd(int16_t file);
void BuildDiskPath(uint8_t *path, int16_t disk, int16_t drive, uint8_t *name);

#endif

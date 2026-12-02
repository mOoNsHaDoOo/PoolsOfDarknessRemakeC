/* disk_dir.h - module m4fb90 ($4FB90-$4FE22): disk settings, directory
 * scan of a disk of the game, tile library, decode buffer.
 * Hand-written interface of src/disk_dir.c. */
#ifndef POD_DISK_DIR_H
#define POD_DISK_DIR_H

void SetDiskPromptHook(int32_t hook, int16_t use_volumes, int32_t unused, int16_t save_disk);
int8_t ScanDiskDirFirst(int16_t disk, int32_t path, int32_t extension, int16_t want_files, int16_t want_dirs);
int32_t ScanDirNextFiltered(uint8_t *is_dir);    /* returns the name (char *) or 0 */
void InitTileLibrary(void);
void ShutdownHookNop2(void);
void LoadTileLibrary(int16_t disk, int32_t name, int16_t group);
void AllocDBBuffer(int32_t size);

#endif

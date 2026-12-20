/* disk_dir.h - module m4fb90 ($4FB90-$4FE22): disk settings, directory
 * scan of a disk of the game, tile library, decode buffer.
 * Hand-written interface of src/disk_dir.c. */
#ifndef POD_DISK_DIR_H
#define POD_DISK_DIR_H

void SetDiskPromptHook(void (*hook)(int16_t kind, int16_t disk, char *text), int16_t use_volumes,
                       char *disk_name, int16_t save_disk);
int8_t ScanDiskDirFirst(int16_t disk, char *path, char *extension, int16_t want_files,
                        int16_t want_dirs);
char *ScanDirNextFiltered(uint8_t *is_dir);
void InitTileLibrary(void);
void CloseTileLibrary(void);
void LoadTileLibrary(int16_t disk, char *name, int16_t group);
void AllocDBBuffer(int32_t size);

#endif

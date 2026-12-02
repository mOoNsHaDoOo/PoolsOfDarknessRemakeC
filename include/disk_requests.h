/* disk_requests.h - module m27030 ($27030-$273D8): display modes, disk
 * requests, title lines, write protected save disk.
 * Hand-written interface of src/disk_requests.c. */
#ifndef POD_DISK_REQUESTS_H
#define POD_DISK_REQUESTS_H

/* the InfoData block of dos.library Info() */
struct DiskInfoData {
    int32_t num_soft_errors;
    int32_t unit_number;
    int32_t disk_state;         /* ID_WRITE_PROTECTED 80, ID_VALIDATING 81, ID_VALIDATED 82 */
    int32_t num_blocks;
    int32_t num_blocks_used;
    int32_t bytes_per_block;
    int32_t disk_type;
    int32_t volume_node;
    int32_t in_use;
};

void DisplayHookNop(void);
void IconHookNop(void);
void SwitchDisplayMode(int16_t mode);
void ShowDiskRequest(int16_t show, int16_t disk, int32_t format);
void InsertDiskMessage(int16_t unused, int16_t disk, int32_t format);
void PrintTitleCredits(void);
int32_t StoreSaveDiskPath(int16_t unused, int32_t path);
void CheckSaveDisk(void);

#endif

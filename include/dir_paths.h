/* dir_paths.h - module m56aee ($56AEE-$56EB6): printer output, the
 * directory scan of the load/save requesters and the path of the current
 * directory.  Hand-written interface of src/dir_paths.c. */
#ifndef POD_DIR_PATHS_H
#define POD_DIR_PATHS_H

/* the parts of the dos.library structures the module reads */
struct PodBString {                     /* BSTR: length byte, then the text */
    uint8_t length;
    char text[1];
};

struct PodDosListEntry {                /* struct DeviceList */
    int32_t next;                       /* BPTR to the next entry */
    int32_t type;                       /* DLT_ */
    int32_t task;                       /* handler process: same for a drive and its disk */
    int32_t unused[7];
    int32_t name;                       /* BPTR to a PodBString */
};

struct PodDosInfo {                     /* struct DosInfo */
    int32_t mc_name;
    int32_t dev_info;                   /* BPTR to the first PodDosListEntry */
};

struct PodRootNode {                    /* struct RootNode */
    int32_t task_array;
    int32_t console_segment;
    uint8_t time[12];
    int32_t restart_seg;
    int32_t info;                       /* $18 BPTR to PodDosInfo */
};

struct PodDosLibrary {                  /* struct DosLibrary */
    uint8_t library[0x22];
    struct PodRootNode *root;           /* $22 */
};

struct PodProcess {                     /* struct Process */
    uint8_t task_and_port[0x98];
    int32_t current_dir;                /* $98 lock of the current directory */
};

struct PodFileInfoBlock {               /* struct FileInfoBlock */
    int32_t disk_key;
    int32_t dir_entry_type;
    char file_name[108];                /* $08 */
    int32_t protection;
    int32_t entry_type;                 /* $78 < 0: a file */
    int32_t size;
    int32_t num_blocks;
    int32_t date[3];
    char comment[80];
    uint8_t reserved[36];
};

void ClosePrinter(void);
void PrinterPutChar(int16_t ch);
int16_t PrinterOk(void);
int16_t IsVolumeMounted(char *device);
int16_t ScanDirFirst(char *path);
int32_t ScanDirNext(void);
int16_t DirEntryIsDir(void);
int32_t VolumeDeviceName(char *name, int16_t type);
void GetCurrentDirPath(char *path);

#endif

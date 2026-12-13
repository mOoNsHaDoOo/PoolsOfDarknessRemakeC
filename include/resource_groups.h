/* resource_groups.h - module m511f0 ($511F0-$516D2): resources: address
 * and size of each, groups grown, shrunk, read from files.
 * Hand-written interface of src/resource_groups.c. */
#ifndef POD_RESOURCE_GROUPS_H
#define POD_RESOURCE_GROUPS_H

#define RESOURCE_IDS     48     /* ResourceIndex entries */
#define RES_FREE_SIZE    (-1)   /* ResourceSize: room left (groups not used count as free) */
#define RES_AREA_SIZE    (-2)   /* ResourceSize: the whole area */
#define NO_GROUP         (-1)   /* ResourceIndex entry: not loaded */
#define NOT_LOADED       0x80   /* bit 7 of a ResourceIndex entry (NO_GROUP) */

int8_t GrowLastGroup(int32_t bytes);
void DropLastGroup(void);
int16_t FreeResource(int16_t id);
void ResetResources(char *name);
int16_t ReadRestIntoGroup(int16_t file);
int8_t ReadFileIntoGroup(int16_t file, int32_t size);
void LoadResourceFile(int16_t disk, char *name, int16_t id);
uint8_t *ResourceAddr(int16_t id);
int32_t ResourceSize(int16_t id);
int32_t ResizeResourceGroup(int16_t id, int32_t delta);
void ResourceShift(int16_t id, int32_t offset, int32_t delta);

#endif

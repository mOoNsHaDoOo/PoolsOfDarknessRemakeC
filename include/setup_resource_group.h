/* setup_resource_group.h - module m50d3a ($50D3A-$50F04): resource groups
 * (one per file loaded).
 * Hand-written interface of src/setup_resource_group.c. */
#ifndef POD_SETUP_RESOURCE_GROUP_H
#define POD_SETUP_RESOURCE_GROUP_H

void FreeBlockMemory(void);
int8_t SetupResourceGroup(int32_t name, int16_t id);    /* name: char * */

#endif

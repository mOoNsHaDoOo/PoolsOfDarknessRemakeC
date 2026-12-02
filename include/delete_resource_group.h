/* delete_resource_group.h - module m516d2 ($516D2-$51952): deleting and
 * purging resource groups.  Hand-written interface of
 * src/delete_resource_group.c. */
#ifndef POD_DELETE_RESOURCE_GROUP_H
#define POD_DELETE_RESOURCE_GROUP_H

void ResourceMoveBytes(void *src, void *dst, int32_t count);
void DeleteResourceGroup(int16_t group);
int8_t PurgeResourceGroup(int16_t for_group);
void CheckResourceId(int16_t id);

#endif

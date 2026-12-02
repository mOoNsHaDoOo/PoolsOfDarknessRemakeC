/* dump_resource_groups.h - module m50f04 ($50F04-$51194): appending to the
 * last resource group, the dump of the groups when memory runs out.
 * Hand-written interface of src/dump_resource_groups.c. */
#ifndef POD_DUMP_RESOURCE_GROUPS_H
#define POD_DUMP_RESOURCE_GROUPS_H

int32_t AppendToLastGroup(int32_t source, int16_t length);
void DumpResourceGroups(int32_t need);

#endif

/* load_picture.h - module m2bff2 ($2BFF2-$2C2F0): loading and freeing
 * pictures.  Hand-written interface of src/load_picture.c. */
#ifndef POD_LOAD_PICTURE_H
#define POD_LOAD_PICTURE_H

#include "pod_shared.h"

/* a picture: one of the 16 PictureSlots ($74D88); a picture handle is a
 * pointer to its slot (NULL: none) */
#ifndef POD_PICTURE_SLOT
#define POD_PICTURE_SLOT
#endif

extern __far char LoadPictureEmptyStrings[];          /* $2BFF2: not code (3 empty strings), in assembler */
void FreePicture(struct PictureSlot **handle);
int32_t ReadPictureBlock(int16_t file);
void SetPictureGroup(int16_t group);
void LoadPicture(char *name, int16_t id, int16_t kind, int16_t mask, struct PictureSlot **handle);

#endif

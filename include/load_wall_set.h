/* load_wall_set.h - module m4bcde ($4BCDE-$4BD9A): loading a wall set and
 * freeing the backdrop pictures.  Hand-written interface of
 * src/load_wall_set.c. */
#ifndef POD_LOAD_WALL_SET_H
#define POD_LOAD_WALL_SET_H

void FreeBackdrop(void);
void LoadWallSet(int16_t wall_set, int16_t slot);

#endif

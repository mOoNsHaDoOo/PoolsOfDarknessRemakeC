/* sky_ground.h - module m4aa02 ($4AA02-$4AF88): the temple menu and its
 * full restoration of the party, the overhead map of an area, the memory
 * of the 3D view, sky and ground behind the walls.  Hand-written interface
 * of src/sky_ground.c. */
#ifndef POD_SKY_GROUND_H
#define POD_SKY_GROUND_H

void FullyRestoreParty(void);
void TempleMenu(void);
void DrawOverheadMap(int16_t x, int16_t y, int16_t facing);
void AllocViewMemory(void);
void SetSkyGround(int16_t sky, int16_t sky2, int16_t horizon, int16_t ground);
void DrawSkyGround(void);

#endif

/* load_sprite.h - module m2051a ($2051A-$20714): loading an encounter
 * monster, free squares in front of the party, encounter sprite and picture.
 * Hand-written interface of src/load_sprite.c. */
#ifndef POD_LOAD_SPRITE_H
#define POD_LOAD_SPRITE_H

/* monster, items, effects: addresses of a Player*, Item*, Effect* */
void LoadMonster(int16_t id, uint8_t *monster, uint8_t *items, uint8_t *effects);
int8_t FreeStepsInDirection(int16_t x, int16_t y, int16_t facing);
void LoadSprite(int16_t sprite, int16_t picture, int16_t distance, uint8_t *shown);

#endif

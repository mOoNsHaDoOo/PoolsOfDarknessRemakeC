/* effect_fire_heals.h - module m2584c ($2584C-$25920): magical stone, a
 * creature healed by fire.  Hand-written interface of src/effect_fire_heals.c. */
#ifndef POD_EFFECT_FIRE_HEALS_H
#define POD_EFFECT_FIRE_HEALS_H

void EffectMagicalStone(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectFireHeals(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

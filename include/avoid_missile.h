/* avoid_missile.h - module m24be8 ($24BE8-$24C8A): protection from spells
 * below level 8, dodging missiles.
 * Hand-written interface of src/avoid_missile.c. */
#ifndef POD_AVOID_MISSILE_H
#define POD_AVOID_MISSILE_H

void EffectBlockSpellsBelow8(struct Player *pl, struct Effect *ef, int16_t removing);
void AvoidMissile(struct Player *pl, int16_t chance);

#endif

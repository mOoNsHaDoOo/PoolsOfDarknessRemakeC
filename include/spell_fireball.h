/* spell_fireball.h - module m419a4 ($419A4-$41BB0): fireball, haste.
 * Hand-written interface of src/spell_fireball.c. */
#ifndef POD_SPELL_FIREBALL_H
#define POD_SPELL_FIREBALL_H

#include "pod_shared.h"


void SpellFireball(void);
void CounterEffectOnSide(int16_t effect, int16_t side, int32_t message);
void SpellHaste(void);

#endif

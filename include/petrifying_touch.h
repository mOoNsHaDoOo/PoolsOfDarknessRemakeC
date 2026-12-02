/* petrifying_touch.h - module m25344 ($25344-$253BE): poisonous and
 * petrifying attacks.  Hand-written interface of src/petrifying_touch.c. */
#ifndef POD_PETRIFYING_TOUCH_H
#define POD_PETRIFYING_TOUCH_H

void EffectPoisonAttack(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectPetrifyingTouch(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

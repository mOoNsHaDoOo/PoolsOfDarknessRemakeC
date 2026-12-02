/* haste_effect.h - module m24b36 ($24B36-$24BE8): accursed, blink, haste.
 * Hand-written interface of src/haste_effect.c. */
#ifndef POD_HASTE_EFFECT_H
#define POD_HASTE_EFFECT_H

void AccursedEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void BlinkEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void HasteEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

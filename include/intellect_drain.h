/* intellect_drain.h - module m253be ($253BE-$25514): half damage from some
 * weapons, intellect drain.  Hand-written interface of src/intellect_drain.c. */
#ifndef POD_INTELLECT_DRAIN_H
#define POD_INTELLECT_DRAIN_H

void EffectHalveDamageKindLow(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectHalveDamageKind80(struct Player *pl, struct Effect *ef, int16_t removing);
void IntellectDrain(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

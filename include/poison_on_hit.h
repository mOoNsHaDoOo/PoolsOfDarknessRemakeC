/* poison_on_hit.h - module m25160 ($25160-$25344): magic weapons needed,
 * ring of fire resistance, regeneration, minor globe, poison.
 * Hand-written interface of src/poison_on_hit.c. */
#ifndef POD_POISON_ON_HIT_H
#define POD_POISON_ON_HIT_H

void EffectGazeReflectableNop(void);
void EffectNeedsMagicWeapon(int16_t min_bonus);
void EffectNeedsPlus3Weapon(void);
void EffectFireResistRing(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectRegeneration(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectMinorGlobe(struct Player *pl, struct Effect *ef, int16_t removing);
void PoisonOnHit(struct Player *pl, int16_t save_bonus);

#endif

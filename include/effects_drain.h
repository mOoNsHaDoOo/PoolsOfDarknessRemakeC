/* effects_drain.h - module m24da8 ($24DA8-$25160): hit point drain,
 * prayer, fire shields, ring of invisibility, globe of invulnerability,
 * petrifying gaze.  Hand-written interface of src/effects_drain.c. */
#ifndef POD_EFFECTS_DRAIN_H
#define POD_EFFECTS_DRAIN_H

void HitPointDrainEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectToHitMinus4FlagBit2(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectToHitMinus4FlagBit5(struct Player *pl, struct Effect *ef, int16_t removing);
void PrayerEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void FireShieldHotEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void FireShieldColdEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EmptyEffectHandler3(void);
void InvisibilityRingEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectGlobeOfInvulnerability(struct Player *pl, struct Effect *ef, int16_t removing);
void PetrifyingGaze(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

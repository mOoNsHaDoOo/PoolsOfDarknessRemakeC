/* strength_drain_effect.h - module m24c8a ($24C8A-$24DA8): the weapon in
 * use, protection from normal missiles, slow, strength drain.
 * Hand-written interface of src/strength_drain_effect.c. */
#ifndef POD_STRENGTH_DRAIN_EFFECT_H
#define POD_STRENGTH_DRAIN_EFFECT_H

struct Item *CurrentWeaponItem(struct Player *pl);
void ProtNormalMissilesEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void SlowEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void StrengthDrainEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

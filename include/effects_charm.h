/* effects_charm.h - module m26128 ($26128-$26432): level drain, fire
 * damage, giants, stun, charm, paladin cures, fear, zapping shield.
 * Hand-written interface of src/effects_charm.c. */
#ifndef POD_EFFECTS_CHARM_H
#define POD_EFFECTS_CHARM_H

void EffectDrainOneLevel(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectDrainTwoLevels(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectNeedsPlus1Weapon(void);
void EffectFireDamage4d6(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectRangerGiantDamage(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectStunned(struct Player *pl, struct Effect *ef, int16_t removing);
void CharmEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectFireDamage2d6(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectPaladinCureUses(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectFrightenedEnd(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectZapAttackers(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

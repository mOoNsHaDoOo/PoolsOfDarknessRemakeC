/* effects_special.h - module m259d0 ($259D0-$25C98): special abilities of
 * monsters and items.  Hand-written interface of src/effects_special.c. */
#ifndef POD_EFFECTS_SPECIAL_H
#define POD_EFFECTS_SPECIAL_H

void EffectPoisonAttackMinus2(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectParalyzeAdjacentTarget(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectDisplacement(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectImmuneFear(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectImmuneFire(void);
void EffectConSaveBonus(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectResistCharmSleep90(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectConSaveBonusMagic(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectImmuneCold(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectRandomSecondAttacks(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectTerrifyAura(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

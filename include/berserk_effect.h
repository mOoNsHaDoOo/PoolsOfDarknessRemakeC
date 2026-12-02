/* berserk_effect.h - module m25684 ($25684-$2584C): faerie fire, immunity
 * to dragon breath and disease, magical boots, slaying weapons, berserk.
 * Hand-written interface of src/berserk_effect.c. */
#ifndef POD_BERSERK_EFFECT_H
#define POD_BERSERK_EFFECT_H

void EffectMagicallyHighlighted(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectImmuneDragonBreath(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectMagicalBootsSpeed(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectSlayerDamage(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectImmuneDisease(struct Player *pl, struct Effect *ef, int16_t removing);
void BerserkEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

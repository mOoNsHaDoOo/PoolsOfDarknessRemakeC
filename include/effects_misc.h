/* effects_misc.h - module m240e0 ($240E0-$243FC): effect handlers for
 * dispelling evil, protections, resistances, charm, barkskin, slow poison,
 * shield, silence.
 * Hand-written interface of src/effects_misc.c.  Effect handlers take
 * (creature, effect record, removing flag). */
#ifndef POD_EFFECTS_MISC_H
#define POD_EFFECTS_MISC_H

void DispellingEvilEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ImmuneElectricityEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectToHitPlus1Flag2Bit2(struct Player *pl, struct Effect *ef, int16_t removing);
void ProtFromEvilEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ProtFromGoodEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ResistColdEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void CharmedEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void BarkskinEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EmptyEffectHandler(void);
void SlowPoisonEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EmptyEffectHandler2(void);
void ShieldEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ResistCharmEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ResistFireEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void SilencedEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

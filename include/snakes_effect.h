/* snakes_effect.h - module m23fae ($23FAE-$240E0): cancelling the incoming
 * damage, bless, curse, prayer, snakes.
 * Hand-written interface of src/snakes_effect.c.  Effect handlers take
 * (creature, effect record, removing flag). */
#ifndef POD_SNAKES_EFFECT_H
#define POD_SNAKES_EFFECT_H

void CancelIncomingEffect(int16_t kind);
int8_t AddEffectUnlessSuppressed(struct Player *pl, int16_t type, int16_t param, int16_t duration);
void CancelDamageOfType(int16_t kinds);
void EndTurnEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void AddSaveAndHitBonus(struct Player *pl, struct Effect *ef, int16_t removing);
void BlessEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void CurseEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void SnakesEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

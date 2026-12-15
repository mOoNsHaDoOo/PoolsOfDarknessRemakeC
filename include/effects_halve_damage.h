/* effects_halve_damage.h - module m25920 ($25920-$259D0): half damage from
 * weak weapons, slain by a special weapon.
 * Hand-written interface of src/effects_halve_damage.c. */
#ifndef POD_EFFECTS_HALVE_DAMAGE_H
#define POD_EFFECTS_HALVE_DAMAGE_H

void EffectHalveDamageBelowPlus3(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectHalveDamageBelowPlus4(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectSlainByBlessedBolts(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

/* age_clouds.h - module m23b9e ($23B9E-$23EFA): healing, reviving a
 * combatant, the clouds of the combat map.
 * Hand-written interface of src/age_clouds.c. */
#ifndef POD_AGE_CLOUDS_H
#define POD_AGE_CLOUDS_H

#include "pod_shared.h"




int8_t HealPlayer(Player *pl, int16_t amount, int16_t limit);
int8_t ReviveCombatant(Player *pl, int16_t hp, int32_t message);
void PaintCloudCells(void);
void AgeClouds(int16_t dispel);

#endif

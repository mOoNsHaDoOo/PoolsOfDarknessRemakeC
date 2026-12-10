/* combat_attacks.h - module m18334 ($18334-$18A0C): a step on the combat
 * map and the attacks it provokes (guards, enemies left behind), fleeing
 * the combat.
 * Hand-written interface of src/combat_attacks.c. */
#ifndef POD_COMBAT_ATTACKS_H
#define POD_COMBAT_ATTACKS_H

#include "pod_shared.h"

void GuardAttacks(struct Player *mover);
void CombatStep(struct Player *mover, int16_t dir);
void CombatAttacks(struct Player *mover, int16_t dir);
int8_t CombatFlee(struct Player *pl);

#endif

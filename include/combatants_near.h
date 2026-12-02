/* combatants_near.h - module m2a854 ($2A854-$2AAD2): sides of the combat,
 * combatants within a range, distance, end of a turn.
 * Hand-written interface of src/combatants_near.c. */
#ifndef POD_COMBATANTS_NEAR_H
#define POD_COMBATANTS_NEAR_H

#include "pod_shared.h"


int8_t IsPartySide(struct Player *pl);
void CountCombatSides(void);
int8_t CombatantsNear(struct Player *pl, int16_t range, int16_t own_side);
int8_t CombatantDistance(struct Player *pl, struct Player *target);
int8_t ResetCombatTurn(struct Player *pl);
int8_t CombatGuard(struct Player *pl);

#endif

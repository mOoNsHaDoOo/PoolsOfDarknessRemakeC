/* combat_main_loop.h - module m137fa ($137FA-$13F6C): the rounds of a
 * combat and the turn of a combatant.
 * Hand-written interface of src/combat_main_loop.c. */
#ifndef POD_COMBAT_MAIN_LOOP_H
#define POD_COMBAT_MAIN_LOOP_H

void BuildTurnOrder(void);
void CombatMainLoop(void);
void CombatantTurn(struct Player *pl);
void PlayerCombatTurn(struct Player *pl);

#endif

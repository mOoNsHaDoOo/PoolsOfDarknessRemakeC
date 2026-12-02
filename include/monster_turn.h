/* monster_turn.h - module m16f84 ($16F84-$1747C): the turn of a combatant
 * moved by the computer (monsters, and party members on automatic
 * control), its end, and the keys checked during it.
 * Hand-written interface of src/monster_turn.c. */
#ifndef POD_MONSTER_TURN_H
#define POD_MONSTER_TURN_H

int8_t MonsterTurn(struct Player *mon);
int8_t MonsterEndTurn(struct Player *mon);
int8_t CheckCombatHotkeys(struct Player *mon);

#endif

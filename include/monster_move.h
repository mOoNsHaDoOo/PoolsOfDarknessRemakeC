/* monster_move.h - module m16828 ($16828-$16F84): decisions and steps of
 * a combatant under the computer's control.
 * Hand-written interface of src/monster_move.c. */
#ifndef POD_MONSTER_MOVE_H
#define POD_MONSTER_MOVE_H

int8_t AiTryTurnUndead(struct Player *pl);
int8_t AiTryUseItem(struct Player *pl);
int8_t AiTryCast(struct Player *pl);
int8_t AiStepDirection(struct Player *pl, int16_t try, int16_t base, uint8_t *off_map);
void MonsterMove(struct Player *pl);

#endif

/* turn_undead.h - module m18a0c ($18A0C-$18E30): attacks of the round,
 * whether an attack is allowed, turning undead.
 * Hand-written interface of src/turn_undead.c. */
#ifndef POD_TURN_UNDEAD_H
#define POD_TURN_UNDEAD_H

void ComputeAttacksThisRound(struct Player *pl);
int8_t HalfRound(int16_t attacks);
int8_t CanAttack(struct Player *attacker, struct Player *target, int16_t same_side_ok);
void TurnUndead(struct Player *cleric);

#endif

/* cannot_carry.h - module m339c6 ($339C6-$33CD2): can a character take one
 * more item, cycling the party member with the keys, choosing a spell from
 * a list.  Hand-written interface of src/cannot_carry.c. */
#ifndef POD_CANNOT_CARRY_H
#define POD_CANNOT_CARRY_H

int8_t CannotCarry(struct Player *pl, int16_t may_stack, struct Item *item);
void CyclePartyMember(int16_t key);
/* cursor: the address of an int16_t (position in the list, -1 at first);
 * has_spells: the address of an int8_t, set to "the list is not empty" */
int8_t ChooseSpell(int16_t list, int16_t mode, int16_t *cursor, int8_t *has_spells);

#endif

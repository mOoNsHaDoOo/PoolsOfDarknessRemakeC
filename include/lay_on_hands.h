/* lay_on_hands.h - module m33cd2 ($33CD2-$33E7A): the paladin powers of the
 * character sheet.  Hand-written interface of src/lay_on_hands.c. */
#ifndef POD_LAY_ON_HANDS_H
#define POD_LAY_ON_HANDS_H

int8_t CanLayOnHands(struct Player *pl);
int8_t CanCureDisease(struct Player *pl);
void LayOnHands(struct Player *paladin);      /* $33D78, assembler */

#endif

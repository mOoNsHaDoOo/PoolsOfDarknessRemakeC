/* paralyzing_poison.h - module m23efa ($23EFA-$23FAE): immunity to kinds
 * of damage, paralyzing poison.
 * Hand-written interface of src/paralyzing_poison.c. */
#ifndef POD_PARALYZING_POISON_H
#define POD_PARALYZING_POISON_H

void CheckDamageTypeImmunity(struct Player *pl);
void ParalyzingPoison(Player *attacker, int16_t unused, int16_t bonus);

#endif

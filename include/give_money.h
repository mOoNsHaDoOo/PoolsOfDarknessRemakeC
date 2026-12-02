/* give_money.h - module m3b7fc ($3B7FC-$3B8A4): coins given to another
 * member.  Hand-written interface of src/give_money.c. */
#ifndef POD_GIVE_MONEY_H
#define POD_GIVE_MONEY_H

void GiveMoney(struct Player **from, struct Player **to, int32_t amount, int16_t coin_type);

#endif

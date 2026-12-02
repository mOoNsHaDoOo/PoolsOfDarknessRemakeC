/* share_pooled_money.h - module m3b8a4 ($3B8A4-$3BDF0): the party's money
 * pool.  Hand-written interface of src/share_pooled_money.c. */
#ifndef POD_SHARE_POOLED_MONEY_H
#define POD_SHARE_POOLED_MONEY_H

#include "pod_shared.h"

#define PLAYER_COINS(pl)  (((struct PlayerCoins *)&(pl)->platinum)->amount)

/* kinds of coin: index of PlayerCoins.coin and of PooledMoney */
#define COIN_PLATINUM  0
#define COIN_GEMS      1
#define COIN_JEWELRY   2

void PoolPartyMoney(void);
int8_t CountPartyMembers(void);
void SharePooledMoney(void);
void DropMoney(struct Player *pl, int32_t amount, int16_t coin_type);
void TakePooledMoney(struct Player *pl, int32_t amount, int16_t coin_type);

#endif

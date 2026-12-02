/* share_pooled_money.c - module m3b8a4 ($3B8A4-$3BDF0) of the original program.
 *
 * The party's money pool (shops, treasure, vault): pooling the coins of
 * every member, sharing the pool out evenly, dropping coins into it and
 * taking coins out of it.  There are three kinds of coin: platinum, gems
 * and jewelry, kept as three words from Player.platinum and as three
 * longs in PooledMoney.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint32_t PooledMoney[3];         /* $76C40 coins in the pool, per type */
extern uint8_t GameMode;                /* $75B12 */
extern uint8_t ShopVisitFlag;            /* the pool is not empty */
extern __far char MsgOverloaded22[];     /* $3BDE4 */

#define COIN_TYPES      3

/* Player.control of the members whose money is pooled: the player
 * characters and the charmed NPCs */
#define CONTROL_PLAYER   0x00
#define CONTROL_CHARMED  0xb3
#define CONTROL_NPC      0x80   /* and above: NPCs */

#define SHARES_MONEY(pl) ((pl)->control == CONTROL_PLAYER || (pl)->control == CONTROL_CHARMED)

/*
 * PoolPartyMoney   [$3b8a4]
 * Puts all the coins of the members into the pool.
 */
void PoolPartyMoney(void)
{
    struct Player *pl;
    int8_t type;

    ShopVisitFlag = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (!SHARES_MONEY(pl))
            continue;
        for (type = 0; type < COIN_TYPES; type++) {
            PooledMoney[type] += PLAYER_COINS(pl)[type];
            SubtractEncumbrance(pl, PLAYER_COINS(pl)[type]);
        }
        SetMem((uint8_t *)PLAYER_COINS(pl), sizeof(struct PlayerCoins), 0);
    }
}

/*
 * CountPartyMembers   [$3b920]
 * Members that get a share of the pool.
 */
int8_t CountPartyMembers(void)
{
    struct Player *pl;
    int8_t count = 0;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (SHARES_MONEY(pl))
            count++;
    }
    return count;
}

/*
 * SharePooledMoney   [$3b94e]
 * Every player character (not the NPCs) gets an equal share of each kind
 * of coin, as far as he can carry it; then the remainders (one more coin
 * each while they last, then what each member can still carry, any member
 * this time) and what is left stays in the pool.
 */
void SharePooledMoney(void)
{
    uint16_t left[COIN_TYPES];     /* coins not given yet */
    uint16_t share[COIN_TYPES];    /* coins per member */
    uint32_t room;                 /* coins a member can still carry */
    struct Player *pl = PartyList;
    uint8_t members;
    int8_t type;

    members = CountPartyMembers();
    SetMem((uint8_t *)share, 4, 0);       /* 4 of the 6 bytes (no effect) */
    SetMem((uint8_t *)left, 4, 0);
    for (type = 0; type < COIN_TYPES; type++) {
        if ((int32_t)PooledMoney[type] > 0) {
            share[type] = (uint16_t)((int32_t)PooledMoney[type] / members);
            left[type] = (uint16_t)((int32_t)PooledMoney[type] % members);
        } else {
            share[type] = 0;
            left[type] = 0;
        }
    }

    /* the shares, jewelry first */
    for (; pl != NULL; pl = pl->next) {
        if (pl->control >= CONTROL_NPC)
            continue;
        for (type = COIN_TYPES - 1; type >= 0; type--) {
            if (!WouldBeOverloaded(pl, share[type], &room)) {
                PLAYER_COINS(pl)[type] += share[type];
                AddEncumbrance(pl, share[type]);
                if (left[type] != 0 && !WouldBeOverloaded(pl, 1, &room)) {
                    PLAYER_COINS(pl)[type]++;
                    AddEncumbrance(pl, 1);
                    left[type]--;
                }
            } else {
                /* only part of the share: the rest is left */
                PLAYER_COINS(pl)[type] += (uint16_t)room;
                left[type] = (uint16_t)(left[type] + share[type] - room);
                AddEncumbrance(pl, (int16_t)room);
            }
        }
    }

    /* the coins left, to whoever can still carry some */
    for (type = COIN_TYPES - 1; type >= 0; type--) {
        if (left[type] == 0)
            continue;
        for (pl = PartyList; pl != NULL; pl = pl->next) {
            room = (uint16_t)(MaxEncumbrance(pl) - pl->encumbrance);
            if ((int32_t)room <= 0)
                continue;
            if ((int32_t)left[type] > (int32_t)room) {
                PLAYER_COINS(pl)[type] += (uint16_t)room;
                AddEncumbrance(pl, (int16_t)room);
                left[type] = (uint16_t)(left[type] - room);
            } else {
                PLAYER_COINS(pl)[type] += left[type];
                AddEncumbrance(pl, left[type]);
                left[type] = 0;
            }
        }
    }

    ShopVisitFlag = 0;
    for (type = 0; type < COIN_TYPES; type++) {
        PooledMoney[type] = left[type];
        if (PooledMoney[type] != 0)
            ShopVisitFlag = 1;
    }
}

/*
 * DropMoney   [$3bcbe]
 * The character drops coins; in a shop, the vault or after a combat they
 * go to the pool, elsewhere they are lost.
 */
void DropMoney(struct Player *pl, int32_t amount, int16_t coin_type)
{
    int8_t type = (int8_t)coin_type;

    PLAYER_COINS(pl)[type] -= (uint16_t)amount;
    SubtractEncumbrance(pl, (int16_t)amount);
    if (GameMode == GM_AFTER_COMBAT || GameMode == GM_SHOP || GameMode == GM_VAULT)
        PooledMoney[type] += amount;
}

/*
 * TakePooledMoney   [$3bd34]
 * The character takes coins from the pool (at most what there is),
 * unless they are too heavy for him.
 */
void TakePooledMoney(struct Player *pl, int32_t amount, int16_t coin_type)
{
    int8_t type = (int8_t)coin_type;
    uint32_t room;

    if (WouldBeOverloaded(pl, amount, &room)) {
        ShowStatus((int32_t)MsgOverloaded22);
        WaitShort();
        FlushKeys();
        return;
    }
    if ((int32_t)PooledMoney[type] < amount)
        amount = PooledMoney[type];
    PooledMoney[type] -= amount;
    PLAYER_COINS(pl)[type] += (uint16_t)amount;
    AddEncumbrance(pl, (int16_t)amount);
}

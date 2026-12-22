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
#include "pod_game.h"

extern __far char MsgOverloaded22[];     /* $3BDE4 */

/* Player.control of the members whose money is pooled: the player
 * characters, also while the computer moves them (CONTROL_CHARMED); not
 * the NPCs */
#define SHARES_MONEY(pl) ((pl)->control == CONTROL_PLAYER || (pl)->control == CONTROL_CHARMED)

/*
 * PoolPartyMoney   [$3b8a4]
 * Puts all the coins of the members into the pool.
 */
void PoolPartyMoney(void)
{
    struct Player *pl;
    int8_t type;

    PoolMoneyLeft = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (!SHARES_MONEY(pl))
            continue;
        for (type = 0; type < COIN_KINDS; type++) {
            PooledMoney[type] += PLAYER_COINS(pl)[type];
            SubtractEncumbrance(pl, PLAYER_COINS(pl)[type]);
        }
        SetMem(PLAYER_COINS(pl), sizeof(struct PlayerCoins), 0);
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
 * The pool is divided by the members SHARES_MONEY counts, but the shares
 * go only to those below CONTROL_NPC: each gets an equal share of each
 * kind of coin, as far as he can carry it, and one more coin while the
 * remainder lasts; then what is left goes to whoever can still carry
 * some (any member this time), and the rest stays in the pool.  The share
 * of a player character under CONTROL_CHARMED is counted but given to
 * nobody, and not kept in the pool either: it is lost (sic; the same in
 * Champions and Death Knights of Krynn).
 */
void SharePooledMoney(void)
{
    uint16_t left[COIN_KINDS];     /* coins not given yet */
    uint16_t share[COIN_KINDS];    /* coins per member */
    uint32_t room;                 /* coins a member can still carry */
    struct Player *pl = PartyList;
    uint8_t members;
    int8_t type;

    members = CountPartyMembers();
    SetMem(share, 4, 0);       /* 4 of the 6 bytes (no effect) */
    SetMem(left, 4, 0);
    for (type = 0; type < COIN_KINDS; type++) {
        if (PooledMoney[type] > 0) {
            share[type] = (uint16_t)(PooledMoney[type] / members);
            left[type] = (uint16_t)(PooledMoney[type] % members);
        } else {
            share[type] = 0;
            left[type] = 0;
        }
    }

    /* the shares, jewelry first */
    for (; pl != NULL; pl = pl->next) {
#ifdef POD_FIX_BUGS
        /* fixed: the shares go to the members counted, a charmed player
         * character included */
        if (!SHARES_MONEY(pl))
            continue;
#else
        if (pl->control >= CONTROL_NPC)
            continue;
#endif
        for (type = COIN_KINDS - 1; type >= 0; type--) {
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
    for (type = COIN_KINDS - 1; type >= 0; type--) {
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

    PoolMoneyLeft = 0;
    for (type = 0; type < COIN_KINDS; type++) {
        PooledMoney[type] = left[type];
        if (PooledMoney[type] != 0)
            PoolMoneyLeft = 1;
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
        ShowStatus(MsgOverloaded22);
        WaitShort();
        FlushKeys();
        return;
    }
    if (PooledMoney[type] < amount)
        amount = PooledMoney[type];
    PooledMoney[type] -= amount;
    PLAYER_COINS(pl)[type] += (uint16_t)amount;
    AddEncumbrance(pl, (int16_t)amount);
}

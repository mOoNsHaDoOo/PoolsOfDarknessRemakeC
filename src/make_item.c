/* make_item.c - module m2b0b0 ($2B0B0-$2B2EA) of the original program.
 *
 * The readied weapon of a combatant: missile weapon, thrown weapon, the
 * ammunition it uses; a new item built from its fields; and the bandaging
 * of the dying party members at the end of a fight.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern struct ItemType *ItemTypes;       /* $76968 table of the item types */
extern struct MemPool ItemPool;          /* $76AE0 */

extern __far char MsgIsBandaged[];       /* $2B2DE */

/* ItemType.weapon_flags */
#define WF_USES_ARROWS   0x01
#define WF_MISSILE       0x08           /* shoots ammunition */
#define WF_STRENGTH      0x04
#define WF_THROWN        0x10           /* the weapon itself flies */
#define WF_USES_BOLTS    0x80
#define WF_NO_AMMO       0x0a           /* missile weapon that needs no ammunition */

#define RD_WEAPON        0
#define RD_ARROWS        11
#define RD_BOLTS         12
#define ITEM_SIZE        0x46

/*
 * HasRangedWeapon   [$2b0b0]
 * The readied weapon reaches beyond the next square.
 */
int8_t HasRangedWeapon(struct Player *pl)
{
    if (pl->readied[RD_WEAPON] == NULL ||
        ItemTypes[pl->readied[RD_WEAPON]->type].range <= 1)
        return 0;
    return 1;
}

/*
 * IsThrowingWeaponReadied   [$2b0e6]
 * A ranged weapon that is thrown with the strength of the arm.
 */
int8_t IsThrowingWeaponReadied(struct Player *pl)
{
    if (!HasRangedWeapon(pl))
        return 0;
    if ((ItemTypes[pl->readied[RD_WEAPON]->type].weapon_flags & (WF_THROWN | WF_STRENGTH)) !=
        (WF_THROWN | WF_STRENGTH))
        return 0;
    return 1;
}

/*
 * GetAmmunition   [$2b132]
 * What the readied weapon shoots: itself when thrown, the readied arrows
 * or bolts for a missile weapon.  True when there is something to shoot
 * (or the weapon needs none).
 */
int8_t GetAmmunition(struct Player *pl, struct Item **ammo)
{
    struct Item *weapon = pl->readied[RD_WEAPON];
    uint8_t flags = 0;
    int8_t ready = 0;

    *ammo = NULL;
    if (weapon != NULL) {
        flags = ItemTypes[weapon->type].weapon_flags;
        if (flags & WF_THROWN)
            *ammo = weapon;
        if (flags & WF_MISSILE) {
            if (flags & WF_USES_ARROWS)
                *ammo = pl->readied[RD_ARROWS];
            if (flags & WF_USES_BOLTS)
                *ammo = pl->readied[RD_BOLTS];
        }
    }
    if (*ammo != NULL || flags == WF_NO_AMMO)
        ready = 1;
    return ready;
}

/*
 * MakeItem   [$2b1aa]
 * A new item from the item pool with the given fields, everything else
 * zero.  Returns the item.
 */
int32_t MakeItem(int16_t type, int16_t word1, int16_t word2, int16_t word3, int16_t bonus, int16_t save_bonus,
              int16_t readied, int16_t ident_flags, int16_t cursed, int16_t weight, int16_t quantity,
              int16_t value, int16_t slot1, int16_t slot2, int16_t slot3)
{
    struct Item *it;

    PoolAlloc((uint8_t *)&it, ITEM_SIZE, (uint8_t *)&ItemPool);
    SetMem((uint8_t *)it, ITEM_SIZE, 0);
    it->type = (uint8_t)type;
    it->name_word[0] = (uint8_t)word1;
    it->name_word[1] = (uint8_t)word2;
    it->name_word[2] = (uint8_t)word3;
    it->bonus = (int8_t)bonus;
    it->save_bonus = (int8_t)save_bonus;
    it->readied = (uint8_t)readied;
    it->ident_flags = (uint8_t)ident_flags;
    it->cursed = (uint8_t)cursed;
    it->weight = weight;
    it->quantity = (uint8_t)quantity;
    it->value = value;
    it->spell_slot[1] = (uint8_t)slot1;
    it->spell_slot[2] = (uint8_t)slot2;
    it->spell_slot[3] = (uint8_t)slot3;
    return (int32_t)it;
}

/*
 * BandageDying   [$2b278]
 * True when a party member is dying.  With bandage, the first one found
 * is bandaged: unconscious, no longer losing hit points.
 */
int8_t BandageDying(int16_t bandage)
{
    struct Player *pl;
    int8_t dying = 0;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->turn->not_party || pl->combat_side != 0 || pl->status != STATUS_DYING)
            continue;
        dying = 1;
        if ((int8_t)bandage) {
            pl->status = STATUS_UNCONSCIOUS;
            pl->turn->rounds_below_zero = 0;
            PlayerMessage(pl, (uint8_t *)MsgIsBandaged, 10, 1);
            bandage = 0;
        }
    }
    return dying;
}

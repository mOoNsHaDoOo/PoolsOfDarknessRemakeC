/* make_item.h - module m2b0b0 ($2B0B0-$2B2EA): readied weapon and
 * ammunition, new items, bandaging.
 * Hand-written interface of src/make_item.c. */
#ifndef POD_MAKE_ITEM_H
#define POD_MAKE_ITEM_H

int8_t HasRangedWeapon(struct Player *pl);
int8_t IsThrowingWeaponReadied(struct Player *pl);
int8_t GetAmmunition(struct Player *pl, struct Item **ammo);
struct Item *MakeItem(int16_t type, int16_t word1, int16_t word2, int16_t word3, int16_t bonus,
                      int16_t save_bonus, int16_t readied, int16_t ident_flags, int16_t cursed,
                      int16_t weight, int16_t quantity, int16_t value, int16_t slot1, int16_t slot2,
                      int16_t slot3);
int8_t BandageDying(int16_t bandage);

#endif

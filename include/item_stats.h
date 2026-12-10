/* item_stats.h - module m28748 ($28748-$28CBC): what the readied items give
 * a character (to-hit, damage, movement, armour class) and item names.
 * Hand-written interface of src/item_stats.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_ITEM_STATS_H
#define POD_ITEM_STATS_H

/* parts of the armour class summed by RecalcStats (ApplyItemProtection) */
enum { ACP_DEXTERITY, ACP_SHIELD, ACP_MAGIC, ACP_RING, ACP_BRACERS, ACP_ARMOR, AC_PARTS };

void SetExploreFrameFlag(int16_t flag);
void ApplyWeaponStats(struct Player *pl);
void ApplyArmorMovement(struct Player *pl, struct Item *it);
void ApplyItemProtection(struct Player *pl, struct Item *it, int8_t *ac, int8_t *magic_armor);
void ApplyEncumbranceMovement(struct Player *pl);
void PrintItemName(int16_t unused_hi, int16_t unused_lo, struct Item *it, int16_t column, int16_t row,
                   int16_t show_readied, int16_t print);

#endif

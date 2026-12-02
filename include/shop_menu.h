/* shop_menu.h - module m3f7ea ($3F7EA-$3FAF0): the shop menu; stopping
 * and starting a song of the music module.
 * Hand-written interface of src/shop_menu.c. */
#ifndef POD_SHOP_MENU_H
#define POD_SHOP_MENU_H

/* the pooled money and the 8 bytes after it, cleared on entering a shop
 * (DATA $76C40) */
struct ShopFunds {
    int32_t pooled;               /* +$00: PooledMoney */
    uint8_t unknown_04[8];        /* +$04: not identified */
};

/* the shop menu's locals that the original keeps in its stack frame, in
 * the same order (the redraw flag of the appraisal is tested even when it
 * was not set, see below) */
struct ShopFrame {
    uint8_t pad;
    uint8_t appraise_redraw;      /* -5: AppraiseGems: the screen must be redrawn */
    uint8_t entry_count;          /* -4: MenuAddEntry */
    uint8_t has_money;            /* -3: TreasureAvailable: money left */
    uint8_t has_treasure;         /* -2: TreasureAvailable: anything left */
    uint8_t view_flag;            /* -1: CharacterViewMenu */
};

void ShopMenu(void);
void ResumeMusic(void);
void PlayModuleSong(int16_t song);

#endif

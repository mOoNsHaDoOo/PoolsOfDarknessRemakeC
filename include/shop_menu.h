/* shop_menu.h - module m3f7ea ($3F7EA-$3FAF0): the shop menu; stopping
 * and starting a song of the music module.
 * Hand-written interface of src/shop_menu.c. */
#ifndef POD_SHOP_MENU_H
#define POD_SHOP_MENU_H

/* the shop menu's locals that the original keeps in its stack frame, in
 * the same order (the redraw flag of the appraisal is tested even when it
 * was not set, see below) */
struct ShopFrame {
    uint8_t pad;                  /* -6 never used */
    uint8_t appraise_redraw;      /* -5: AppraiseGems: the screen must be redrawn */
    uint8_t entry_count;          /* -4: MenuAddEntry */
    uint8_t has_items;            /* -3: TreasureAvailable: items left (the goods of the shop) */
    uint8_t has_money;            /* -2: TreasureAvailable: money left in the pool */
    uint8_t view_done;            /* -1: *done of CharacterViewMenu (not read) */
};

void ShopMenu(void);
void ResumeMusic(void);
void PlayModuleSong(int16_t song);

#endif

/* reset_game_state.h - module m2dbf8 ($2DBF8-$2DDC0): game state of a new
 * game, loading of ITEM.DAT.
 * Hand-written interface of src/reset_game_state.c. */
#ifndef POD_RESET_GAME_STATE_H
#define POD_RESET_GAME_STATE_H

/* A record of ITEM.DAT: the part of an Item from Item.type on (the
 * treasure and shop commands copy it there).  ItemDataBlock holds
 * ITEM_RECORDS records; the file fills them from record 1 on. */
struct ItemRecord {
    uint8_t type;                   /* $FF: empty record */
    uint8_t pad_01;
    uint8_t name_word[3];
    int8_t bonus;
    int8_t save_bonus;
    uint8_t readied;
    uint8_t ident_flags;
    uint8_t cursed;
    uint16_t weight;
    uint8_t quantity;
    uint8_t pad_0d;
    uint16_t value;
    uint8_t spell_slot[4];
};
#define ITEM_RECORDS    255
#define ITEM_FILE_SIZE  ((ITEM_RECORDS - 1) * 20)   /* bytes of ITEM.DAT */

void ResetGameState(void);
int16_t ReadItemDataBlock(int16_t file);
void LoadItemData(void);

#endif

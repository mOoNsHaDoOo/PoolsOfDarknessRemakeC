/* reset_game_state.h - module m2dbf8 ($2DBF8-$2DDC0): game state of a new
 * game, loading of ITEM.DAT.
 * Hand-written interface of src/reset_game_state.c. */
#ifndef POD_RESET_GAME_STATE_H
#define POD_RESET_GAME_STATE_H

/* records of ItemDataBlock (struct ItemRecord, pod_shared.h) */
#define ITEM_RECORDS    255
#define ITEM_FILE_SIZE  ((ITEM_RECORDS - 1) * 20)   /* bytes of ITEM.DAT */

void ResetGameState(void);
int16_t ReadItemDataBlock(int16_t file);
void LoadItemData(void);

#endif

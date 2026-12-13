/* drop_item_to_vault.h - module m3190a ($3190A-$31FB6): the item screen of
 * a character (ready, use, trade, deposit or drop, halve, join, sell,
 * identify).  Hand-written interface of src/drop_item_to_vault.c. */
#ifndef POD_DROP_ITEM_TO_VAULT_H
#define POD_DROP_ITEM_TO_VAULT_H

/* the message box under the item list (also SellItem) */
#define VAULT_BOX_LEFT    1
#define VAULT_BOX_TOP     0x15
#define VAULT_BOX_BOTTOM  0x16

void DropItemToVault(uint8_t *done);

#endif

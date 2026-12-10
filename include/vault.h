/* vault.h - module m4d9b6 ($4D9B6-$4E220): the vault and the screen
 * frames.
 * Hand-written interface of src/vault.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_VAULT_H
#define POD_VAULT_H

#define VAULT_ITEMS      200    /* items the vault holds (records of the vault file, padded) */

void FreeVaultItems(void);
void SetVaultItemCount(int16_t count);
int16_t VaultItemCount(void);
int32_t WriteVault(int16_t file);
int32_t ReadVault(int16_t file);
void VaultMenu(void);
void DrawFrameDivider(int16_t row);
void DrawPlainFrame(void);
void DrawCharacterFrame(void);
void DrawExploreFrame(void);
void DrawPictureFrame(void);
void DrawMemorizeFrame(void);
void DrawCombatFrame(void);
void DrawTextOnlyFrame(void);
void ShowGenFrame(void);
void LoadFrame(int16_t frame);

#endif

/* save_vault_file.c - module m37490 ($37490-$374D8) of the original program.
 *
 * Writes the vault (the items left in storage) of the current save slot.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define VAULT_NONE     'Z'       /* VaultSlot: no vault (imported party) */
#define FILE_SAVE_GAME 'S'

extern uint8_t VaultSlot;                  /* $779E0 */
extern __far char FmtVaultFile2[];       /* $374CC name of a vault file */

/*
 * SaveVaultFile   [$37490]
 */
void SaveVaultFile(void)
{
    char path[41];

    if (VaultSlot == VAULT_NONE)
        return;
    FormatTo((int32_t)path, (int32_t)FmtVaultFile2, (int16_t)(int8_t)VaultSlot);
    LoadFromDisk(FILE_SAVE_GAME, (uint8_t *)path, 1, (uint8_t *)WriteVault);
}

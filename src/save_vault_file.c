/* save_vault_file.c - module m37490 ($37490-$374D8) of the original program.
 *
 * Writes the vault (the items left in storage) of the current save slot.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtVaultFile2[];       /* $374CC name of a vault file */

/*
 * SaveVaultFile   [$37490]
 * Writes the vault in memory to the vault file of slot VaultSlot on the
 * save disk; nothing without a vault slot.
 */
void SaveVaultFile(void)
{
    char path[41];

    if (VaultSlot == VAULT_NONE)
        return;
    FormatTo(path, FmtVaultFile2, (int16_t)(int8_t)VaultSlot);
    LoadFromDisk(DISK_SAVE, path, FILE_REWRITE, FUNCTION_AS(FileCallback, WriteVault));
}

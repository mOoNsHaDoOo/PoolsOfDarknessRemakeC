/* write_save_game.c - module m370b8 ($370B8-$3736C) of the original program.
 *
 * Saving the game in one of the slots A..J: the game state, the position
 * of the party, the game mode and wall sets, the characters, then padding
 * up to the fixed size of a save file.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"
#include "pod_records.h"

#define SAVE_FILE_SIZE   0x2a4c    /* save files are padded to this size */

extern char *SaveWhichGameTitle;          /* $734AA */

extern __far char MsgSaving[];           /* $37346 */
extern __far char FmtSaveSlotName[];     /* $3735B "%s" and the slot letter */
extern __far char SaveNameBase2[];       /* $37360 first part of a saved game name */
extern __far char ExtParty2[];           /* $37367 extension of a saved game */

/*
 * WriteSaveGame   [$370b8]
 * Writes the saved game to the open file (called by RetryFileAccess).
 * The characters are written only while the member count is below 8:
 * with a full party none is written (sic).  Returns true on success.
 */
int32_t WriteSaveGame(int16_t file)
{
    int8_t failed;
    int16_t members;
    Player *pl;
    int32_t pos;

    failed  = FileWrite(file, &GameVars->monster_hit_bonus, GAMEVARS_SAVED) != GAMEVARS_SAVED;
    failed |= FileWrite(file, &PartyX, POSITION_SIZE) != POSITION_SIZE;
    failed |= FileWrite(file, &PrevGameMode, 1) != 1;
    failed |= FileWrite(file, &GameMode, 1) != 1;
    failed |= FILE_WRITE_RECORD(file, &CurrentWallSet, 2, Word) != 2;
    failed |= FILE_WRITE_RECORD(file, &CurrentWallSlot, 2, Word) != 2;

    members = 0;
    for (pl = PartyList; pl != NULL && members < MAX_PARTY; pl = pl->next)
        members++;
    failed |= FILE_WRITE_RECORD(file, &members, 2, Word) != 2;

#ifdef POD_FIX_BUGS
    /* fixed: the members counted are written, a party of 8 included */
    {
        int16_t written;

        pl = PartyList;
        for (written = 0; pl != NULL && written < members; written++) {
            LoadTarget = pl;
            failed |= !WriteCharacterFile(file);
            pl = pl->next;
        }
    }
#else
    for (pl = PartyList; pl != NULL && members < MAX_PARTY; pl = pl->next) {
        LoadTarget = pl;
        failed |= !WriteCharacterFile(file);
    }
#endif

    pos = FileSeek(file, 0, 1);
    if (pos < SAVE_FILE_SIZE &&
        (int32_t)FILE_WRITE_RECORDS(file, ItemDataBlock, (int16_t)(SAVE_FILE_SIZE - pos),
                                    ItemRecord) !=
            SAVE_FILE_SIZE - pos)
        return 0;
    return !failed;
}

/*
 * ChooseSaveSlot   [$37260]
 * Asks for the slot (Esc gives up), writes the game into "SavGam<slot>"
 * and, when the slot changed, saves the vault under the new slot too.
 * A failed save the player gives up is not noticed: RetryFileAccess
 * returns 1 then (sic, see there).
 */
void ChooseSaveSlot(void)
{
    char path[41];
    uint8_t choice;
    char slot;

    do {
        MenuInitEntries(7);
        choice = ChooseMenu(SaveWhichGameTitle, SaveSlotMenu, 0, GameMode == GM_CAMP);
        if (choice < SLOT_COUNT)
            break;
    } while (!SpecialChoiceFlag || choice != KEY_ESC);
    if (choice >= SLOT_COUNT)
        return;

    slot = choice + FIRST_SLOT;
    if (!RequestSaveDisk())
        return;
    ClearStatusLine();
    PrintAt(0, STATUS_ROW, COLOUR_NORMAL, 0, MsgSaving);
    FormatTo(path, FmtSaveSlotName, SaveNameBase2, (int16_t)slot);
    SetFileExtension(path, ExtParty2, 1);
    CharacterSource = SOURCE_SAVE_DISK;
    if (!RetryFileAccess(path, FUNCTION_AS(FileCallback, WriteSaveGame))) {
        ClearStatusLine();
        return;
    }
    if (VaultSlot != (uint8_t)slot) {
        LoadVaultFile();
        VaultSlot = slot;
        SaveVaultFile();
    }
    GameSaved = 1;
    ClearStatusLine();
}

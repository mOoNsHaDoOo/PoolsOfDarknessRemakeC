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

#define GAMEVARS_SAVED   0x400
#define POSITION_SIZE    6
#define MAX_PARTY        8
#define SAVE_FILE_SIZE   0x2a4c    /* save files are padded to this size */
#define SLOT_COUNT       10
#define FIRST_SLOT       'A'
#define SOURCE_SAVED_GAME 1        /* CharacterSource */

extern uint8_t PartyX[POSITION_SIZE];      /* $75F20 */
extern uint8_t PrevGameMode;               /* $7743C */
extern uint8_t GameMode;                   /* $75B12 */
extern int16_t  CurrentWallSet;             /* $75F2C */
extern int16_t  CurrentWallSet2;          /* $75F2E */
extern struct Player *LoadTarget;    /* $74E24 */
extern uint8_t *ItemDataBlock;             /* $76E96 used as padding */
extern uint8_t CharacterSource;            /* $77934 */
extern uint8_t VaultSlot;                  /* $779E0 slot of the vault file loaded */
extern uint8_t GameSaved;                 /* $75B42 the game was saved */
extern char *SaveWhichGameTitle;          /* $734AA */
extern uint8_t *SaveSlotMenu;             /* $73532 entries A .. J */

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

    failed  = FileWrite(file, (int32_t)&GameVars->monster_hit_bonus, GAMEVARS_SAVED) != GAMEVARS_SAVED;
    failed |= FileWrite(file, (int32_t)PartyX, POSITION_SIZE) != POSITION_SIZE;
    failed |= FileWrite(file, (int32_t)&PrevGameMode, 1) != 1;
    failed |= FileWrite(file, (int32_t)&GameMode, 1) != 1;
    failed |= FileWrite(file, (int32_t)&CurrentWallSet, 2) != 2;
    failed |= FileWrite(file, (int32_t)&CurrentWallSet2, 2) != 2;

    members = 0;
    for (pl = PartyList; pl != NULL && members < MAX_PARTY; pl = pl->next)
        members++;
    failed |= FileWrite(file, (int32_t)&members, 2) != 2;

    for (pl = PartyList; pl != NULL && members < MAX_PARTY; pl = pl->next) {
        LoadTarget = pl;
        failed |= !WriteCharacterFile(file);
    }

    pos = FileSeek(file, 0, 1);
    if (pos < SAVE_FILE_SIZE &&
        (int32_t)FileWrite(file, (int32_t)ItemDataBlock, (int16_t)(SAVE_FILE_SIZE - pos)) != SAVE_FILE_SIZE - pos)
        return 0;
    return !failed;
}

/*
 * ChooseSaveSlot   [$37260]
 * Asks for the slot (Esc gives up), writes the game into "SavGam<slot>"
 * and, when the slot changed, saves the vault under the new slot too.
 */
void ChooseSaveSlot(void)
{
    char path[41];
    uint8_t choice;
    char slot;

    do {
        MenuInitEntries(7);
        choice = ChooseMenu((int32_t)SaveWhichGameTitle, SaveSlotMenu, 0, GameMode == GM_CAMP);
        if (choice < SLOT_COUNT)
            break;
    } while (!SpecialChoiceFlag || choice != KEY_ESC);
    if (choice >= SLOT_COUNT)
        return;

    slot = choice + FIRST_SLOT;
    if (!RequestSaveDisk())
        return;
    ClearStatusLine();
    PrintAt(0, 0x18, 10, 0, (int32_t)MsgSaving);
    FormatTo((int32_t)path, (int32_t)FmtSaveSlotName, (int32_t)SaveNameBase2, (int16_t)slot);
    SetFileExtension((uint8_t *)path, (int32_t)ExtParty2, 1);
    CharacterSource = SOURCE_SAVED_GAME;
    if (!RetryFileAccess((uint8_t *)path, (uint8_t *)WriteSaveGame)) {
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

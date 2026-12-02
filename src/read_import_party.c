/* read_import_party.c - module m36b78 ($36B78-$36D62) of the original program.
 *
 * Importing the party of a saved game of the earlier game: the members
 * are read from the save file, the NPCs are dropped.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define PLAYER_SIZE      0x194
#define EFFECT_SIZE      0x0a
#define CONTROL_NPC      0x80
#define IMPORT_PARTY_POS 0x1415   /* offset of the member count in the file */
#define VAULT_IMPORT     'Z'      /* VaultSlot while importing */

extern struct Player *LoadTarget;    /* $74E24 the record ReadImportCharacter fills */
extern uint8_t PlayerPool[];               /* $772D2 */
extern uint8_t EffectPool[];               /* $775A2 */
extern uint8_t PrevAreaStyle;              /* $77AE8 */
extern uint8_t VaultSlot;                  /* $779E0 */
extern char *ImportPath;                 /* $74E2C directory of the files to import */

extern __far char CombatPicPrefix3[];    /* $36D5C prefix of the combat picture files */

/*
 * ReadImportParty   [$36b78]
 * Reads the members from the open file (called by LoadFromDisk).  A
 * player character joins the party; an NPC loses its items and effects
 * (its record stays allocated).  The member read when an error occurs is
 * still handled like the others (sic); after an error the whole party is
 * removed.  Returns true when everything was read.
 */
int16_t ReadImportParty(int16_t file)
{
    int8_t failed;
    int16_t members, i;
    Player *pl;
    Item *next_item;
    Effect *next_effect;

    failed  = FileSeek(file, IMPORT_PARTY_POS, 0) != IMPORT_PARTY_POS;
    failed |= FileRead(file, (int32_t)&members, 2) != 2;

    for (i = 0; !failed && i < members; i++) {
        PoolAlloc((uint8_t *)&pl, PLAYER_SIZE, PlayerPool);
        LoadTarget = pl;
        failed |= !ReadImportCharacter(file);
        if (pl->control < CONTROL_NPC) {
            RecalcStats(pl);
            AddToParty(pl);
        } else {
            while (pl->items != NULL) {
                next_item = pl->items->next;
                FreeItem((uint8_t *)&pl->items);
                pl->items = next_item;
            }
            while (pl->effects != NULL) {
                next_effect = pl->effects->next;
                PoolFree((int32_t)pl->effects, EFFECT_SIZE, EffectPool);
                pl->effects = next_effect;
            }
        }
    }

    if (failed) {
        while (PartyList != NULL) {
            CurrentPlayer = PartyList;
            RemoveCurrentMember(0, 0);
        }
    }
    CurrentPlayer = PartyList;
    return !failed;
}

/*
 * LoadImportParty   [$36cc8]
 * Imports the party saved in file_name (in the import directory) and
 * loads the icons of the members.
 */
void LoadImportParty(int32_t file_name)
{
    char path[79];

    PrevAreaStyle = GameVars->area_style;
    VaultSlot = VAULT_IMPORT;
    strcpy(path, ImportPath);
    AppendPathPart((uint8_t *)path, file_name);
    LoadFromDisk(0, (uint8_t *)path, 0, (uint8_t *)ReadImportParty);

    for (; CurrentPlayer != NULL; CurrentPlayer = CurrentPlayer->next) {
        if (CurrentPlayer->control < CONTROL_NPC)
            LoadCharacterIcon(1);
        else
            LoadCombatSprites((uint8_t *)CombatPicPrefix3, CurrentPlayer->id, CurrentPlayer->icon_slot);
    }
    CurrentPlayer = PartyList;
}

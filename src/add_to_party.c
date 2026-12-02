/* add_to_party.c - module m3736c ($3736C-$37490) of the original program.
 *
 * A character joins the party (at the end, with the first free combat
 * icon slot); freeing two menu lists; loading the vault of the current
 * save slot.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define ICON_SLOTS     8
#define NO_ICON_SLOT   0xff
#define CONTROL_NPC    0x80
#define VAULT_NONE     'Z'       /* VaultSlot: no vault (imported party) */
#define FILE_SAVE_GAME 'S'

extern uint8_t VaultSlot;                  /* $779E0 */
extern __far char FmtVaultFile[];        /* $37484 name of a vault file */

/*
 * AddToParty   [$3736c]
 * Appends pl to the party, makes it the current member and gives it the
 * first combat icon slot no other member uses.  An NPC gets its class
 * abilities computed.
 */
void AddToParty(Player *pl)
{
    Player *p;
    int8_t used[ICON_SLOTS];

    pl->icon_slot = NO_ICON_SLOT;
    if (PartyList == NULL) {
        PartyList = pl;
    } else {
        for (p = PartyList; p->next != NULL; p = p->next)
            ;
        p->next = pl;
    }
    CurrentPlayer = pl;

    SetMem((uint8_t *)used, ICON_SLOTS, 0);
    for (p = PartyList; p != NULL; p = p->next) {
        if (p->icon_slot < ICON_SLOTS)
            used[p->icon_slot] = 1;
    }
    CurrentPlayer->icon_slot = 0;
    while (CurrentPlayer->icon_slot < ICON_SLOTS && used[CurrentPlayer->icon_slot])
        CurrentPlayer->icon_slot++;

    GameVars->party_count++;
    if (pl->control & CONTROL_NPC)
        UpdateClassAbilities(pl);
}

/*
 * FreeMenuPair   [$37432]
 * Frees two menu lists.  The arguments are really two list pointers
 * (longs): the first is first_high:first_low, the second starts with
 * second_high and goes on in the caller's next stack word.  MenuFree gets
 * their addresses on the stack, as in the original.
 */
void FreeMenuPair(int16_t first_high, int16_t first_low, int16_t second_high)
{
    MenuFree((uint8_t *)&first_high);
    MenuFree((uint8_t *)&second_high);
}

/*
 * LoadVaultFile   [$37446]
 * Empties the vault and reads the one of the current save slot.
 */
void LoadVaultFile(void)
{
    char path[41];

    FreeVaultItems();
    if (VaultSlot == VAULT_NONE)
        return;
    FormatTo((int32_t)path, (int32_t)FmtVaultFile, (int16_t)(int8_t)VaultSlot);
    LoadFromDisk(FILE_SAVE_GAME, (uint8_t *)path, 0, (uint8_t *)ReadVault);
}

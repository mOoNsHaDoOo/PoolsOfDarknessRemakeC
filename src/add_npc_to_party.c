/* add_npc_to_party.c - module m36856 ($36856-$368DC) of the original program.
 *
 * A script (EclAddNpc) adds a monster of the monster file to the party as
 * an NPC.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define MAX_PARTY       8
#define PLAYER_SIZE     0x194
#define CONTROL_NPC     0x80     /* Player.control: not a player character */

extern uint8_t PlayerPool[];               /* $772D2 */
extern __far char CombatPicPrefix[];     /* $368D6 prefix of the combat picture files */

/*
 * AddNpcToParty   [$36856]
 * Reads monster number `monster` (items from NewItem), adds it at the end
 * of the party as an NPC with that number as id, and loads its combat
 * pictures.  Nothing happens with a full party.
 */
void AddNpcToParty(int16_t monster)
{
    uint8_t number = (uint8_t)monster;
    Player *npc;

    if (GameVars->party_count >= MAX_PARTY)
        return;
    PoolAlloc((uint8_t *)&npc, PLAYER_SIZE, PlayerPool);
    ReadMonsterRecord(number, 1, npc);
    AddToParty(npc);
    npc->control |= CONTROL_NPC;
    npc->id = number;
    LoadCombatSprites((uint8_t *)CombatPicPrefix, number, npc->icon_slot);
}

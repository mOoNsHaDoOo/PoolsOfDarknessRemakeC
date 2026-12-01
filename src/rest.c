/* rest.c - time the party needs to rest in camp.
 *
 * Resting memorizes the spells selected in each character's spell book and
 * scribes the spells selected on scrolls.  Every spell costs 15 minutes per
 * spell level; the camp menu shows the time needed by the slowest member.
 *
 * Hand-written from the original machine code (functions $10018 and $107A4
 * of module m10000/m107a4); equivalence is checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* high bit: selected for memorizing/scribing */
#define SPELL_ID_MASK    0x7f
#define ITEM_CONTAINER   'I'    /* Item.type: holds other spell items */

/* level of the spell whose id is in the low 7 bits of entry */
#define SPELL_LEVEL(entry)  (SpellTable[(entry) & SPELL_ID_MASK].spell_level)

/*
 * ComputeRestTime   [$107A4]
 * Fills the rest time of the camp menu with the time needed by the slowest
 * party member, then lets the player edit it.  *result receives the answer
 * of the menu prompt.
 */
void ComputeRestTime(UBYTE *result)
{
    struct Player *pl;
    UWORD minutes = 0, m;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        m = PlayerMemorizeMinutes(pl);
        if (minutes < m)
            minutes = m;
    }
    RestHours         = minutes / 60;
    RestTensOfMinutes = (minutes % 60) / 10;
    RestMinutes       = minutes % 10;

    *result = (UBYTE)AskStopResting(1);
    SetMem(&RestTimeField, 0xe, 0);
    ShowPositionLine();
}

/*
 * ItemHoldsSpells   [$445EA]
 * True for the item types that carry spells: scrolls ($27, $28) and
 * containers of spell items ('I').
 */
BYTE ItemHoldsSpells(struct Item *it)
{
    if (it == NULL)
        return 0;
    return (BYTE)(it->type == 0x27 || it->type == 0x28 || it->type == ITEM_CONTAINER);
}

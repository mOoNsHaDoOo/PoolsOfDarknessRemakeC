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

#define SPELLBOOK_SIZE   0x8d   /* entries in Player.spellbook */
#define SPELL_SELECTED   0x80   /* high bit: selected for memorizing/scribing */
#define SPELL_ID_MASK    0x7f
#define ITEM_CONTAINER   'I'    /* Item.unk_2e: holds other spell items */

/* level of the spell whose id is in the low 7 bits of entry */
#define SPELL_LEVEL(entry)  (SpellTable[(entry) & SPELL_ID_MASK].spell_level)

/*
 * PlayerMemorizeMinutes   [$10018]
 * Minutes this character needs to memorize the selected spells and to
 * scribe the selected scroll spells.  Also sets pl->rest_flag:
 *   0 nothing to do, 4 something to learn, 6 a spell above level 2.
 */
WORD PlayerMemorizeMinutes(struct Player *pl)
{
    UBYTE i;
    UBYTE lvl;
    UBYTE book_max = 0, book_sum = 0;       /* spells being memorized */
    UBYTE scroll_max = 0, scroll_sum = 0;   /* spells being scribed */
    UBYTE flag;
    struct Item *it, *holder;

    for (i = 0; i <= SPELLBOOK_SIZE - 1; i++) {
        if ((pl->spellbook[i] & SPELL_SELECTED) && pl->can_memorize) {
            lvl = SPELL_LEVEL(pl->spellbook[i]);
            if (lvl > book_max)
                book_max = lvl;
            book_sum += lvl;
        }
    }

    for (it = pl->items; it != NULL; it = it->next) {
        if (!ItemHoldsSpells(it))
            continue;
        /* a container ('I') is scanned through its chain of contents */
        holder = (it->unk_2e == ITEM_CONTAINER) ? it->contents : it;
        do {
            for (i = 1; i <= 3; i++) {
                if (holder->spell_slot[i] & SPELL_SELECTED) {
                    lvl = SPELL_LEVEL(holder->spell_slot[i]);
                    if (lvl > scroll_max)
                        scroll_max = lvl;
                    scroll_sum += lvl;
                }
            }
            holder = holder->contents;
        } while (it->unk_2e == ITEM_CONTAINER && holder != NULL);
    }

    flag = 0;
    if (book_sum > 0 || scroll_sum > 0)
        flag = 4;
    if (book_max > 2 || scroll_max > 2)
        flag = 6;
    pl->rest_flag = flag;

    return (WORD)(flag * 60 + book_sum * 15 + scroll_sum * 15);
}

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

    *result = (UBYTE)FUN_132b2(1);
    FUN_553be(&RestTimeField, 0xe, 0);
    FUN_2ad2e();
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
    return (BYTE)(it->unk_2e == 0x27 || it->unk_2e == 0x28 || it->unk_2e == ITEM_CONTAINER);
}

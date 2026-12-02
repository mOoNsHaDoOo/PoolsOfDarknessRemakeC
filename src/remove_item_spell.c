/* remove_item_spell.c - module m445EA ($445EA-$4482C) of the original program.
 *
 * Items that hold spells (scrolls and containers of scrolls): which items
 * they are, removing a spell once it is read or scribed, and the message
 * shown when a spell is cast.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define ITEM_SCROLL       0x27   /* Item.type of the scrolls */
#define ITEM_SCROLL2      0x28
#define ITEM_CONTAINER    'I'    /* holds other spell items through contents */
#define SPELL_ID_MASK     0x7f
#define SCROLL_EMPTY      100    /* a scroll whose first name word falls below this is used up */

extern uint8_t GameMode;
extern char *SpellNames[];               /* $7250A name of each spell */
extern uint16_t ItemPool;                   /* $76AE0 pool of the Item records */

extern __far char MsgCastsASpell[];      /* $44814 */
extern __far char MsgSpellName[];        /* $44822 format: "Spell:" and the name */

/*
 * ItemHoldsSpells   [$445EA]
 * True for the item types that carry spells: scrolls ($27, $28) and
 * containers of spell items ('I').
 */
int8_t ItemHoldsSpells(struct Item *it)
{
    if (it == NULL)
        return 0;
    return (int8_t)(it->type == ITEM_SCROLL || it->type == ITEM_SCROLL2 ||
                  it->type == ITEM_CONTAINER);
}

/*
 * RemoveItemSpell   [$4461e]
 * Clears the spell from the item (for a container: from the first scroll
 * inside that holds it).  A plain scroll used up is destroyed; a used up
 * scroll inside a container is unlinked and freed, and when one scroll is
 * left the container becomes that scroll (its record is copied over the
 * container's, keeping the owner's list link).
 */
void RemoveItemSpell(struct Player *owner, struct Item *item, int16_t spell)
{
    struct Item *scroll, *prev, *container;
    struct Item *next;
    uint8_t slot, found_slot = 0;
    int8_t found;

    if (item->type != ITEM_CONTAINER) {
        for (slot = 1; slot <= 3; slot++) {
            if ((item->spell_slot[slot] & SPELL_ID_MASK) == (uint8_t)spell)
                found_slot = slot;          /* the last one holding it */
        }
        if (found_slot == 0)
            return;
        item->spell_slot[found_slot] = 0;
        item->name_word[0]--;
        if (item->name_word[0] < SCROLL_EMPTY)
            DestroyItem(owner, (struct Player *)item);     /* (item) */
        return;
    }

    container = item;
    scroll = item;
    found = 0;
    while (scroll->contents != NULL && !found) {
        prev = scroll;
        scroll = scroll->contents;
        for (slot = 1; slot <= 3; slot++) {
            if ((scroll->spell_slot[slot] & SPELL_ID_MASK) == (uint8_t)spell) {
                found_slot = slot;
                found = 1;
            }
        }
    }
    if (!found)
        return;
    scroll->spell_slot[found_slot] = 0;
    scroll->name_word[0]--;
    if (scroll->name_word[0] >= SCROLL_EMPTY)
        return;
    prev->contents = scroll->contents;
    container->quantity--;
    if (container->quantity == 1) {
        next = container->next;
        MoveMem((uint8_t *)container->contents, (uint8_t *)container, sizeof(struct Item));
        container->contents = NULL;
        container->next = next;
    }
    if (scroll != NULL)
        PoolFree((int32_t)scroll, sizeof(struct Item), (uint8_t *)&ItemPool);
}

/*
 * CastSpellMessage   [$44742]
 * In combat: "casts a spell" on the caster and the spell's name on the
 * menu line.  Elsewhere: caster's name, the text (e.g. "casts") and the
 * spell's name in the text area, shown for the game speed's delay.
 */
void CastSpellMessage(struct Player *caster, int32_t text, int16_t spell)
{
    int32_t line;
    int16_t column;

    if (GameMode == GM_COMBAT) {
        PlayerMessage(caster, (uint8_t *)MsgCastsASpell, 10, 1);
        ClearMenuLine();
        line = FormatText((int32_t)MsgSpellName, SpellNames[(uint8_t)spell]);
        PrintAt(0, 0x17, 10, 0, line);
    } else {
        ClearTextArea(1, 0x12, 0x26, 0x16);
        PrintPlayerName(caster, 1, 0x13, 0);
        column = StrLength((int32_t)caster->name) + 2;
        PrintAt(column, 0x13, 10, 0, text);
        PrintAt(1, 0x14, 10, 0, (int32_t)SpellNames[(uint8_t)spell]);
        WaitGameSpeed();
        ClearMessageArea();
    }
}

/* scribe_next_scroll.c - module m12f56 ($12F56-$131A2) of the original
 * program.
 *
 * While the party rests, a magic-user copies the scroll spells he marked
 * ("Scribe" in the camp magic menu) into his spell book, one at a time;
 * the spell disappears from the scroll.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgHasScribed[];      /* $1318A */
extern __far char MsgHasScribed2[];     /* $13196, same text */

extern uint8_t FixingInCamp;              /* $75B11 the rest comes from "Fix" (no studying) */

#define SPELL_SELECTED   0x80   /* marked to be scribed */
#define SPELL_ID_MASK    0x7f
#define ITEM_CONTAINER   'I'

/* a slot holds a spell marked to be scribed */
#define MARKED(slot)     ((uint8_t)(slot) > SPELL_SELECTED)

/* copies the spell of slot into the spell book of pl and takes it off the
 * scroll */
static void scribe(struct Player *pl, struct Item *scroll, uint8_t slot_value, char *msg)
{
    uint8_t spell = slot_value & SPELL_ID_MASK;

    pl->known_spells[(spell - 1) / 8] |= BitMasks[(spell - 1) % 8];
    RemoveItemSpell(pl, (struct Player *)scroll, spell);
    PrintRestTime(0);
    CastSpellMessage(pl, (int32_t)msg, spell);
}

/*
 * ScribeNextScroll   [$12f56]
 * As MemorizeNextSpell for the marked scroll spells: when *learned is 0
 * the first marked spell is scribed and *learned set; the next marked
 * spell stops the search and its level is returned (0: nothing left, or
 * during "Fix").  The item given to RemoveItemSpell is the container, not
 * the scroll inside it, as in the original.
 */
int8_t ScribeNextScroll(struct Player *pl, uint8_t *learned)
{
    uint8_t next_level = 0;
    uint8_t slot;
    struct Item *it, *scroll;

    if (FixingInCamp)
        return 0;
    for (it = pl->items; it != NULL && next_level == 0; it = it->next) {
        if (!ItemHoldsSpells(it))
            continue;
        if (it->type == ITEM_CONTAINER) {
            scroll = it->contents;
            for (LoopCounter = 1; LoopCounter <= (int16_t)it->quantity; LoopCounter++) {
                for (slot = 1; slot <= 3 && next_level == 0; slot++) {
                    if (!MARKED(scroll->spell_slot[slot]))
                        continue;
                    if (*learned) {
                        next_level = SpellTable[scroll->spell_slot[slot] & SPELL_ID_MASK].spell_level;
                    } else {
                        scribe(pl, it, scroll->spell_slot[slot], MsgHasScribed);
                        *learned = 1;
                    }
                }
                scroll = scroll->contents;
            }
        } else {
            for (slot = 1; slot <= 3 && next_level == 0; slot++) {
                if (!MARKED(it->spell_slot[slot]))
                    continue;
                if (*learned) {
                    next_level = SpellTable[it->spell_slot[slot] & SPELL_ID_MASK].spell_level;
                } else {
                    scribe(pl, it, it->spell_slot[slot], MsgHasScribed2);
                    *learned = 1;
                }
            }
        }
    }
    return next_level;
}

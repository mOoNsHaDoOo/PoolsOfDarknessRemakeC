/* scribe_menu.c - module m10b10 ($10B10-$10EB0) of the original program.
 *
 * The scribe entry of the camp magic menu: a magic-user copies spells
 * from the scrolls he carries into his spell book.  A spell chosen here is
 * marked on its scroll (bit 7 of the spell slot) and is copied while the
 * party rests.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgNoCopyableScrolls[];  /* $10E14 */
extern __far char MsgSpellAlreadyKnown[];  /* $10E2C */
extern __far char MsgAlreadyScribing[];    /* $10E48 */
extern __far char MsgAlreadyScribing2[];   /* $10E6C, same text */
extern __far char MsgCannotScribe[];       /* $10E90 */

/* the character knows spell n: bit (n-1) % 8 of known_spells[(n-1) / 8] */
static int16_t knows_spell(uint8_t spell)
{
    return (int8_t)CurrentPlayer->known_spells[(spell - 1) / 8] & BitMasks[(spell - 1) % 8];
}

/* a spell slot of the scroll holds spell, already marked to be scribed */
#define SLOT_MARKED_WITH(slot, spell) \
    (((slot) & SPELL_SELECTED) && ((slot) & SPELL_ID_MASK) == (spell))

/* looks for the spell already marked on a carried scroll and shows a
 * message; on a plain scroll the message is shown once per marked slot
 * holding the spell (the original does the same) */
static int8_t already_scribing(uint8_t spell)
{
    struct Item *it, *scroll;
    int8_t found = 0;
    uint8_t n, slot;

    for (it = CurrentPlayer->items; it != NULL && !found; it = it->next) {
        if (!ItemHoldsSpells(it))
            continue;
        if (it->type == IT_BUNDLE) {
            scroll = it->contents;
            for (n = 1; n <= it->quantity; n++) {
                for (slot = 1; slot <= 3; slot++) {
                    if (!found && SLOT_MARKED_WITH(scroll->spell_slot[slot], spell)) {
                        ShowStatus(MsgAlreadyScribing);
                        found = 1;
                    }
                }
                scroll = scroll->contents;
            }
        } else {
            for (slot = 1; slot <= 3; slot++) {
                if (SLOT_MARKED_WITH(it->spell_slot[slot], spell)) {
                    ShowStatus(MsgAlreadyScribing2);
                    found = 1;
                }
            }
        }
    }
    return found;
}

/* marks the first slot holding the spell (unmarked) on the first carried
 * item (or scroll inside a container) that has it; the item type is not
 * checked */
static void mark_for_scribing(uint8_t spell)
{
    struct Item *it, *scroll;
    int8_t found = 0;
    uint8_t n, slot;

    for (it = CurrentPlayer->items; it != NULL && !found; it = it->next) {
        if (it->type == IT_BUNDLE) {
            scroll = it->contents;
            for (n = 1; n <= it->quantity; n++) {
                slot = 1;
                do {
                    if (scroll->spell_slot[slot] == spell) {
                        scroll->spell_slot[slot] |= SPELL_SELECTED;
                        found = 1;
                    }
                    slot++;
                } while (slot <= 3 && !found);
                scroll = scroll->contents;
                if (found)
                    n = it->quantity;        /* leave the container */
            }
        } else {
            slot = 1;
            do {
                if (it->spell_slot[slot] == spell) {
                    it->spell_slot[slot] |= SPELL_SELECTED;
                    found = 1;
                }
                slot++;
            } while (slot <= 3 && !found);
        }
    }
}

/*
 * ScribeMenu   [$10b10]
 * Shows the scroll spells already marked (keep or clear them), then lets
 * the player choose spells from the carried scrolls: a spell already known,
 * already marked, or of a level the character cannot learn is refused.
 */
void ScribeMenu(void)
{
    int8_t done = 0, redraw;
    uint8_t spell;
    int8_t listed;            /* output of BuildSpellList/ChooseSpell: list not empty */
    int16_t cursor;            /* position in the list, kept by ChooseSpell */
    struct SpellInfo *info;

    if (!CanUseMagicHere(MAGIC_SCRIBE))
        return;

    cursor = -1;
    listed = BuildSpellList(6);
    if (listed) {
        redraw = 1;
        spell = ChooseSpell(6, 9, &cursor, &listed);
        if (spell == 0)
            CancelPendingScribe(CurrentPlayer);
        else
            done = 1;
    } else {
        redraw = 0;
    }
    cursor = -1;

    while (!done) {
        spell = ChooseSpell(3, 3, &cursor, &listed);
        if (spell == 0) {
            done = 1;
            if (listed)
                redraw = 1;
            else
                PlayerMessage(CurrentPlayer, MsgNoCopyableScrolls, PANEL_MESSAGE_ROW, 1);
            continue;
        }
        redraw = 1;
        if (knows_spell(spell)) {
            ShowStatus(MsgSpellAlreadyKnown);
            continue;
        }
        if (already_scribing(spell))
            continue;
        info = &SpellTable[spell];
        if (CurrentPlayer->spells_per_level[SLOTS((int8_t)info->spell_class,
                                                  info->spell_level)] == 0)
            ShowStatus(MsgCannotScribe);
        else
            mark_for_scribing(spell);
    }

    if (cursor != -1) {
        /* the spells just marked: confirm them or clear them */
        cursor = -1;
        spell = ChooseSpell(6, 9, &cursor, &listed);
        if (spell == 0)
            CancelPendingScribe(CurrentPlayer);
    }
    if (redraw)
        RedrawScreen();
}

/* use_item_in_combat.c - module m32a52 ($32A52-$32D7A) of the original program.
 *
 * "Use" in the item screen (also in combat): casting a spell from a scroll
 * (or a bundle of scrolls) or from a magic item.  Magic-users and clerics
 * read scrolls; a thief above level 9 manages it three times out of four.
 * A magic item loses a charge (or a piece of the group); without charges
 * left it is gone.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "inventory_vars.h"
#include "pod_game.h"


/* messages of this module (code hunk) */
extern __far char MsgUsesAnItem[];       /* $32D60 */
extern __far char MsgItemLabel[];        /* $32D6D */
extern __far char MsgOops[];             /* $32D73 */

#define ITEM_CONTAINER   'I'    /* Item.type: a bundle of scrolls */
#define EFFECT_PASSIVE   0x80   /* Item.spell_slot[3]: works while readied */

/* lists of ChooseSpell */
#define LIST_SCROLL      2
#define LIST_BUNDLE      7

#define CL_THIEF_SCROLLS 9      /* a thief above this level reads scrolls */

/* the spell numbers of some magic items differ from those of the spell
 * list: the items cast the variants $7F..$89 */
static uint8_t item_spell(uint8_t spell)
{
    switch (spell) {
    case 0x39: return 0x7f;
    case 0x3b: return 0x80;
    case 0x3c: return 0x81;
    case 0x3d: return 0x82;
    case 0x3e: return 0x83;
    case 0x3f: return 0x84;
    case 0x40: return 0x85;
    case 0x41: return 0x86;
    case 0x5f: return 0x87;
    case 0x61: return 0x88;
    case 0x63: return 0x89;
    }
    return spell;
}

static void cast(uint8_t spell, uint8_t *done)
{
    CastSpell(spell, (int8_t)CurrentPlayer->auto_control, 0, done);
}

/*
 * UseItemInCombat   [$32a52]
 * *done: set when the character's combat turn is over.
 */
void UseItemInCombat(struct Item *item, uint8_t *done)
{
    int16_t cursor = -1;           /* position in the spell list */
    int8_t has_spells;
    uint8_t spell = 0;

    SpellFromItem = 0;
    if (ItemHoldsSpells(item)) {
        ScrollBeingRead = item;
        if (ScrollBeingRead->type == ITEM_CONTAINER)
            spell = ChooseSpell(LIST_BUNDLE, 1, (uint8_t *)&cursor, (int32_t)&has_spells);
        else
            spell = ChooseSpell(LIST_SCROLL, 1, (uint8_t *)&cursor, (int32_t)&has_spells);
    } else if (item->spell_slot[2] != 0 && item->spell_slot[3] < EFFECT_PASSIVE) {
        SpellFromItem = 1;
        spell = item->spell_slot[2] & 0x7f;
    }
    if (spell == 0) {
        *done = 0;
        return;
    }

    if (GameMode == GM_COMBAT && !CurrentPlayer->auto_control)
        CenterViewOnCursor();
    if (SpellFromItem) {
        PlayerMessage(CurrentPlayer, (uint8_t *)MsgUsesAnItem, 10, 0);
        if (GameMode == GM_COMBAT) {
            PrintAt(0, 0x17, 10, 0, (int32_t)MsgItemLabel);
            PrintItemName((int16_t)((uint32_t)CurrentPlayer >> 16), (int16_t)(uint32_t)CurrentPlayer,
                          item, 5, 0x17, 0, 1);
        } else {
            PrintItemName((int16_t)((uint32_t)CurrentPlayer >> 16), (int16_t)(uint32_t)CurrentPlayer,
                          item, 1, 0x16, 0, 1);
        }
        WaitShort();
        ClearMessageArea();
    }
    SpellFromItem = 1;

    if (ItemHoldsSpells(item)) {
        ClearMessageArea();
        if ((uint8_t)ClassLevel(CurrentPlayer, CL_MAGE) > 0 ||
            (uint8_t)ClassLevel(CurrentPlayer, CL_CLERIC) > 0)
            cast(spell, done);
        else if ((uint8_t)ClassLevel(CurrentPlayer, CL_THIEF) > CL_THIEF_SCROLLS &&
                 RollDice(1, 100) <= 75)
            cast(spell, done);
        else
            PlayerMessage(CurrentPlayer, (uint8_t *)MsgOops, TextRow + 1, 1);
    } else {
        spell = item_spell(spell);
        cast(spell, done);
    }
    SpellFromItem = 0;
    if (GameMode == GM_COMBAT && SpellTable[spell].combat_usable)
        *done = ResetCombatTurn(CurrentPlayer);

    if (!*done)
        return;
    /* the spell was cast: it is used up */
    if (ItemHoldsSpells(item)) {
        RemoveItemSpell(CurrentPlayer, (Player *)item, spell);
    } else if (item->spell_slot[1] != 0) {
        if (item->quantity > 1) {
            item->quantity--;
        } else {
            item->spell_slot[1]--;
            if (item->spell_slot[1] == 0)
                DestroyItem(CurrentPlayer, (Player *)item);
        }
    }
}

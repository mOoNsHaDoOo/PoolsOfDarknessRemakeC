/* use_item_in_combat.c - module m32a52 ($32A52-$32D7A) of the original program.
 *
 * The use command of the item screen (also in combat): casting a spell from
 * a scroll (or a bundle of scrolls) or from a magic item.  Magic-users and
 * clerics read scrolls; a thief above level 9 manages it three times out of
 * four.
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

#define CL_THIEF_SCROLLS 9      /* a thief above this level reads scrolls */

/* the spell numbers of some magic items differ from those of the spell
 * list: the items cast the variants $7F..$89 */
static uint8_t item_spell(uint8_t spell)
{
    switch (spell) {
    case SP_ITEM_POTION_OF_SPEED: return SP_POTION_OF_SPEED;
    case SP_ITEM_POTION_OF_FROST: return SP_POTION_OF_FROST;
    case SP_ITEM_JAVELIN_OF_LIGHTNING: return SP_JAVELIN_OF_LIGHTNING;
    case SP_ITEM_WAND_OF_PARALYZATION: return SP_WAND_OF_PARALYZATION;
    case SP_ITEM_POTION_OF_HEALING: return SP_POTION_OF_HEALING;
    case SP_ITEM_ELIXIR_OF_YOUTH: return SP_ELIXIR_OF_YOUTH;
    case SP_ITEM_NECKLACE_OF_MISSILES: return SP_NECKLACE_OF_MISSILES;
    case SP_ITEM_WAND_OF_MAGIC_MISSILES: return SP_WAND_OF_MAGIC_MISSILES;
    case SP_ITEM_SCROLL_OF_PROTECTION: return SP_SCROLL_OF_PROTECTION;
    case SP_ITEM_POTION_OF_INVISIBILITY: return SP_POTION_OF_INVISIBILITY;
    case SP_ITEM_POTION_OF_EXTRA_HEALING: return SP_POTION_OF_EXTRA_HEALING;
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
        if (ScrollBeingRead->type == IT_BUNDLE)
            spell = ChooseSpell(LIST_CONTAINER, 1, &cursor, &has_spells);
        else
            spell = ChooseSpell(LIST_ITEM, 1, &cursor, &has_spells);
    } else if (item->spell_slot[2] != 0 && item->spell_slot[3] < EFFECT_PASSIVE) {
        SpellFromItem = 1;
        spell = item->spell_slot[2] & SPELL_ID_MASK;
    }
    if (spell == 0) {
        *done = 0;
        return;
    }

    if (GameMode == GM_COMBAT && !CurrentPlayer->auto_control)
        CenterViewOnCursor();
    if (SpellFromItem) {
        PlayerMessage(CurrentPlayer, MsgUsesAnItem, PANEL_MESSAGE_ROW, 0);
        if (GameMode == GM_COMBAT) {
            PrintAt(0, MESSAGE_ROW, COLOUR_NORMAL, 0, MsgItemLabel);
            PrintItemName((int16_t)(ADDR_TO_ULONG(CurrentPlayer) >> 16),
                          (int16_t)ADDR_TO_ULONG(CurrentPlayer), item, 5, MESSAGE_ROW, 0, 1);
        } else {
            PrintItemName((int16_t)(ADDR_TO_ULONG(CurrentPlayer) >> 16),
                          (int16_t)ADDR_TO_ULONG(CurrentPlayer), item, 1, 0x16, 0, 1);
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
            PlayerMessage(CurrentPlayer, MsgOops, TextRow + 1, 1);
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
        RemoveItemSpell(CurrentPlayer, item, spell);
    } else if (item->spell_slot[1] != 0) {
        if (item->quantity > 1) {
            item->quantity--;
        } else {
            item->spell_slot[1]--;
            if (item->spell_slot[1] == 0)
                DestroyItem(CurrentPlayer, item);
        }
    }
}

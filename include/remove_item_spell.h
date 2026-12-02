/* remove_item_spell.h - module m445EA ($445EA-$4482C): items that hold spells,
 * removing a spell from a scroll, the "casts a spell" message.
 * Hand-written interface of src/remove_item_spell.c. */
#ifndef POD_REMOVE_ITEM_SPELL_H
#define POD_REMOVE_ITEM_SPELL_H

int8_t ItemHoldsSpells(struct Item *it);
void RemoveItemSpell(struct Player *owner, struct Item *item, int16_t spell);
void CastSpellMessage(struct Player *caster, int32_t text, int16_t spell);

#endif

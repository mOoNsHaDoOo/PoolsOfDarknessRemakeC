/* spell_targets.h - module m45728 ($45728-$46142): spell lists for the menus,
 * range and duration of a spell, applying a spell to its targets.
 * Hand-written interface of src/spell_targets.c. */
#ifndef POD_SPELL_TARGETS_H
#define POD_SPELL_TARGETS_H

/* kinds of list for BuildSpellList and ChooseSpell */
enum { LIST_MEMORIZED, LIST_KNOWN, LIST_ITEM, LIST_SCROLLS, LIST_LEARNABLE,
       LIST_SELECTED, LIST_SCROLLS_SELECTED, LIST_CONTAINER };

void AddItemSpells(int16_t selected_only, int16_t skip_wands);
void GatherItemSpells(int16_t selected_only);
void CollectItemSpells(int16_t selected_only, int16_t skip_wands);
int8_t BuildSpellList(int16_t kind);
int8_t SpellRange(int16_t spell);
int16_t SpellDuration(int16_t spell);
void ApplySpellToTargets(int16_t spell, int16_t effect_param, int16_t call_on_remove,
                         int16_t damage, int16_t damage_type, char *text);
void ChooseSpellTargets(int16_t spell, int16_t unused, uint8_t *ok);

#endif

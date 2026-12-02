/* apply_spell_to_side.h - module m40522 ($40522-$405DA): spells on one
 * side of the combat, bless.
 * Hand-written interface of src/apply_spell_to_side.c. */
#ifndef POD_APPLY_SPELL_TO_SIDE_H
#define POD_APPLY_SPELL_TO_SIDE_H

void SpellNoEffect(void);
void ApplySpellToSide(int16_t side, int32_t message);
void SpellBless(void);

#endif

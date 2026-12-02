/* memorize_next_spell.h - module m12e80 ($12E80-$12F56): memorizing the
 * selected spells while resting.
 * Hand-written interface of src/memorize_next_spell.c. */
#ifndef POD_MEMORIZE_NEXT_SPELL_H
#define POD_MEMORIZE_NEXT_SPELL_H

int8_t MemorizeNextSpell(struct Player *pl, uint8_t *learned);

#endif

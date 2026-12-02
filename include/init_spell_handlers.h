/* init_spell_handlers.h - module m44B98 ($44B98-$452EE): the spell and
 * special attack handler tables, spell classes a character can use, the
 * spell list menu.
 * Hand-written interface of src/init_spell_handlers.c. */
#ifndef POD_INIT_SPELL_HANDLERS_H
#define POD_INIT_SPELL_HANDLERS_H

void InitSpellHandlersPart1(void);
void InitSpellHandlers(void);            /* $44D32, assembler */
int8_t CanUseSpellClass(struct Player *pl, int16_t spell, int16_t from_scroll);
int8_t SpellListMenu(int16_t mode, int16_t *selection);

#endif

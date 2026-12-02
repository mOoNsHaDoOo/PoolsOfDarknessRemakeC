/* character_view_menu.h - module m3149a ($3149A-$3190A): the menu of the
 * character sheet (items, spells, trade, drop, lay on hands, ...) and the
 * question before scroll spells are lost.
 * Hand-written interface of src/character_view_menu.c. */
#ifndef POD_CHARACTER_VIEW_MENU_H
#define POD_CHARACTER_VIEW_MENU_H

void CharacterViewMenu(uint8_t *done);
int8_t AskLoseScrollSpells(struct Item *item);

#endif

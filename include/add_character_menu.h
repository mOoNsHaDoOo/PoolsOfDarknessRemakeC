/* add_character_menu.h - module m280e0 ($280E0-$283DE): adding saved
 * characters to the party.  Hand-written interface of src/add_character_menu.c. */
#ifndef POD_ADD_CHARACTER_MENU_H
#define POD_ADD_CHARACTER_MENU_H

#define MARK_IN_PARTY    '*'    /* first character of the line of a member of the party */

int8_t IsNameInParty(char *name);
void AddCharacterMenu(void);

#endif

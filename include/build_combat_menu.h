/* build_combat_menu.h - module m13f6c ($13F6C-$142C4): the combat menu
 * and the end of a combat round.
 * Hand-written interface of src/build_combat_menu.c. */
#ifndef POD_BUILD_COMBAT_MENU_H
#define POD_BUILD_COMBAT_MENU_H

#define MENU_MODE_MOVING 4      /* SetMenuMode: moving a combatant */

void BuildCombatMenu(struct Player *pl, uint8_t *choice);
void EndCombatRound(uint8_t *over);

#endif

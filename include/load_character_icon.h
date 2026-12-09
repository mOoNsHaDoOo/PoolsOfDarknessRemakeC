/* load_character_icon.h - module m355c2 ($355C2-$35790): the combat icon of
 * the current character.  Hand-written interface of
 * src/load_character_icon.c. */
#ifndef POD_LOAD_CHARACTER_ICON_H
#define POD_LOAD_CHARACTER_ICON_H

#define ICON_PARTS       6      /* parts of an icon with their own colours (icon_colour[]) */

void LoadCharacterIcon(int16_t with_colours);

#endif

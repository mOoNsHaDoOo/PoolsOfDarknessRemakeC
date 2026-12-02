/* choose_character.h - module m2aef2 ($2AEF2-$2B0B0): combat view on the
 * cursor, choice of a party member.
 * Hand-written interface of src/choose_character.c. */
#ifndef POD_CHOOSE_CHARACTER_H
#define POD_CHOOSE_CHARACTER_H

void CenterViewOnCursor(void);
void ChooseCharacter(int32_t prompt, int16_t allow_none, int16_t mode, struct Player **chosen);

#endif

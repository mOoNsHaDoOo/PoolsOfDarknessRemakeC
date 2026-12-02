/* camp_options.h - module m1120a ($1120A-$11722): the magic menu of the
 * camp, the party order, the difficulty and the game speed.
 * Hand-written interface of src/camp_options.c. */
#ifndef POD_CAMP_OPTIONS_H
#define POD_CAMP_OPTIONS_H

void CampMagicMenu(uint8_t *done);
void MoveMemberUp(void);
void MoveMemberDown(void);
void PartyOrderMenu(void);
void DifficultyMenu(void);
void GameSpeedMenu(void);

#endif

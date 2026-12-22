/* new_character.h - module m1d9a4 ($1D9A4-$1E6C4): icon editor loop,
 * starting levels, ability limits, racial abilities, name.
 * Hand-written interface of src/new_character.c. */
#ifndef POD_NEW_CHARACTER_H
#define POD_NEW_CHARACTER_H

#include "pod_shared.h"

/* RaceAgeTable (DATA $7119C): ages by race (10 bytes a race); from these
 * ages the abilities change */
struct RaceAges {
    uint16_t base;                      /* never read */
    uint16_t middle_age;                /* years: above each age the abilities change */
    uint16_t old;
    uint16_t venerable;
    uint16_t ancient;
};



int8_t EditCombatIcon(void);
void SetStartingLevels(struct Player *pl);
void ApplyAbilityLimits(int16_t ability, struct Player *pl);
void ApplyRaceTraits(struct Player *pl);
int8_t AskCharacterName(struct Player *pl);

#endif

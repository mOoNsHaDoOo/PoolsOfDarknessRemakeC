/* dual_class.h - module m4be16 ($4BE16-$4CE6A): what the classes and
 * levels of a character give (spell slots, attacks, saving throws, thief
 * skills, usable weapons) and the dual-class menu of human characters.
 * Hand-written interface of src/dual_class.c. */
#ifndef POD_DUAL_CLASS_H
#define POD_DUAL_CLASS_H

#include "pod_shared.h"


/* saving throws per level, 5 kinds (DATA $7189E, $6E bytes per class) */
struct ClassSaves {
    uint8_t by_level[22][5];            /* [level][SAVE_VS_*]: the value to roll */
};


/* the eight thief skills of a thief level (DATA $71EAC) */
struct ThiefSkills {
    uint8_t skill[8];                   /* base value of each skill (Player.thief_skill) */
};

/* racial adjustment of the thief skills (RaceThiefAdjust, DATA $71F3C) */
struct RaceThiefSkills {
    int8_t skill[8];                    /* added to each skill */
};

/* dexterity adjustment of the first five thief skills (DATA $71F6C, from
 * dexterity 9) */
struct DexThiefSkills {
    int8_t skill[5];                    /* added to each of the five skills */
};

void LimitSpellsByInt(Player *pl);
void ComputeSpellSlots(Player *pl);
void UpdateClassAbilities(Player *pl);
void ComputeClericSpells(Player *pl);
void ComputeSavingThrows(Player *pl);
void ComputeThiefSkills(Player *pl);
int8_t CanDualClassTo(int16_t new_class, Player *pl);
int8_t DualClassMenu(Player *pl);

#endif

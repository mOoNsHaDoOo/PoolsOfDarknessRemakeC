/* breath_weapon.h - module m44370 ($44370-$445EA): dragon breath in combat.
 * Hand-written interface of src/breath_weapon.c. */
#ifndef POD_BREATH_WEAPON_H
#define POD_BREATH_WEAPON_H

#define MAX_USES         3      /* breaths of a dragon in a combat */

void BreathWeapon(struct Player *monster, struct Effect *breath);

#endif

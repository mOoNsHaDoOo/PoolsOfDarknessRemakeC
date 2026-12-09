/* potion_of_healing.h - module m420f8 ($420F8-$42134): potion of healing.
 * Hand-written interface of src/potion_of_healing.c. */
#ifndef POD_POTION_OF_HEALING_H
#define POD_POTION_OF_HEALING_H

/* hit points given by a potion of healing (and of extra healing): 2d4 + 2 */
#define HEAL_DICE        2
#define HEAL_SIDES       4
#define HEAL_BONUS       2

void PotionOfHealing(void);

#endif

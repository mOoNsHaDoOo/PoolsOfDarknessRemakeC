/* train_character.h - module m4ceea ($4CEEA-$4D9B6): classes and levels,
 * experience per level, training.
 * Hand-written interface of src/train_character.c.
 * Argument types follow the original ABI: byte and word arguments are
 * passed as 16-bit words (int16_t), pointers as 32-bit longs. */
#ifndef POD_TRAIN_CHARACTER_H
#define POD_TRAIN_CHARACTER_H

#define NO_CLASS         0x11  /* class index: none (HumanFormerClass, HumanCurrentClass, ...) */

int8_t HumanFormerClass(struct Player *pl);
int8_t HumanCurrentClass(struct Player *pl);
int8_t DualClassLevel(struct Player *pl);
int8_t IsHuman(struct Player *pl);
int8_t FormerClassActive(struct Player *pl);
int16_t ClassLevel(struct Player *pl, int16_t cls);
int32_t ExperienceForLevel(struct Player *pl, int16_t level, int16_t cls);
void TrainCharacter(void);

#endif

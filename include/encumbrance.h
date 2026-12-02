/* encumbrance.h - module m3b3b8 ($3B3B8-$3B63E): fields of the modify
 * screen, weight of the coins carried.
 * Hand-written interface of src/encumbrance.c. */
#ifndef POD_ENCUMBRANCE_H
#define POD_ENCUMBRANCE_H

void DrawModifyField(int16_t highlight, int16_t field);
void ForgetMageSpells(void);
int8_t WouldBeOverloaded(struct Player *pl, int32_t amount, uint32_t *room);
int16_t MaxEncumbrance(struct Player *pl);
void SubtractEncumbrance(struct Player *pl, int16_t amount);
void AddEncumbrance(struct Player *pl, int16_t amount);
void AddPlatinum(int16_t amount);

#endif

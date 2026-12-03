/* starting_items.h - module m1fdf2 ($1FDF2-$2051A): spells and equipment
 * of a new character; reading ECL operands, starting and loading the ECL
 * program of an area.
 * Hand-written interface of src/starting_items.c. */
#ifndef POD_STARTING_ITEMS_H
#define POD_STARTING_ITEMS_H

void GrantStartingSpells(Player *pl);
void GiveStartingEquipment(Player *pl);
void RedrawView(void);
void StartingItemsStub(void);                   /* empty, unused */
void EclReadOperands(int16_t count);
int16_t EclEvalOperand(int16_t n);
void EclStartArea(void);
void LoadEclProgram(int16_t area);

#endif

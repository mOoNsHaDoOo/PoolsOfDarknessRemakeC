/* ecl_monsters.h - module m2ddc0 ($2DDC0-$2E420): ECL commands EXIT, GOTO,
 * GOSUB, COMPARE, arithmetic, RANDOM, SAVE, LOAD CHARACTER, SETUP MONSTER,
 * LOAD MONSTER; the "load a saved game" request.
 * Hand-written interface of src/ecl_monsters.c. */
#ifndef POD_ECL_MONSTERS_H
#define POD_ECL_MONSTERS_H

void SetLoadGameRequested(int16_t requested);
int8_t IsLoadGameRequested(void);
void EclExit(void);
void EclGoto(void);
void EclGosub(void);
void EclCompare(void);
void EclArithmetic(void);
void EclRandom(void);
void EclSave(void);
void EclLoadCharacter(void);
void EclSetupMonster(void);
void EclLoadMonster(void);

#endif

/* ecl_protection.h - module m3060a ($3060A-$30918): ECL commands SURPRISE,
 * PARLAY, ENCOUNTER MENU, PROTECTION; waiting for a key with a timeout and
 * the title pictures.
 * Hand-written interface of src/ecl_protection.c. */
#ifndef POD_ECL_PROTECTION_H
#define POD_ECL_PROTECTION_H

void EclSurprise(void);
void EclParlay(void);
void EclEncounterMenu(void);
void EclProtection(void);
void DoNothing(void);
int8_t WaitKeyTimeout(int16_t delay);
void ShowFullPicture(int32_t name, int16_t index, int16_t palette, int16_t fade);
void ShowTitlePictures(void);

#endif

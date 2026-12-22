/* ecl_encounter_shop.h - module m3060a ($3060A-$30918): ECL commands ENCOUNTER
 * EXIT, SOUND, $29 (nothing), SHOP; waiting for a key with a timeout and
 * the title pictures.
 * Hand-written interface of src/ecl_encounter_shop.c. */
#ifndef POD_ECL_ENCOUNTER_SHOP_H
#define POD_ECL_ENCOUNTER_SHOP_H

#define NO_KEY         ' '      /* WaitKeyTimeout: the time ran out */

void EclEncounterExit(void);
void EclSound(void);
void EclEncounterMenu(void);
void EclShop(void);
void DoNothing(void);
int8_t WaitKeyTimeout(int16_t delay);
void ShowFullPicture(char *name, int16_t index, int16_t palette, int16_t fade);
void ShowTitlePictures(void);

#endif

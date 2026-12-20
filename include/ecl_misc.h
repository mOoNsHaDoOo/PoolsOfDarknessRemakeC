/* ecl_misc.h - module m2121e ($2121E-$2199C): menus of the ECL scripts,
 * COMPARE flags, GOSUB, one step forward, ROB, skipping a command after a
 * false IF, party speed range, DAMAGE message.
 * Hand-written interface of src/ecl_misc.c. */
#ifndef POD_ECL_MISC_H
#define POD_ECL_MISC_H

int8_t EclHorizontalChoice(char *title, char *text, int16_t allow_esc, int16_t pic_id);
void EclListMenu(char *prompt, char *text, int16_t left, int16_t top, int16_t right, int16_t bottom,
                 TextLine *list, int16_t unused_8, uint8_t *redraw, int16_t *position,
                 TextLine **chosen);
void SetStringCompareFlags(char *a, char *b);
void SetCompareFlags(int16_t a, int16_t b);
void EclPushReturn(int16_t n);
void StepPosition(void);
void RobMoney(int16_t percent, Player *pl);
void RobItems(int16_t chance, Player *pl);
void EclSkipCommand(void);
void PartySpeedRange(uint8_t *fastest, uint8_t *slowest);
void ShowDamage(int16_t damage, Player *pl);

#endif

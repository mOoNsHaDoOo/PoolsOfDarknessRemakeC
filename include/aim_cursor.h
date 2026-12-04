/* aim_cursor.h - module m1aa22 ($1AA22-$1B466): aiming at a combatant
 * (the player's cursor, the computer's choice of target) and the
 * Ctrl-X cheat.
 * Hand-written interface of src/aim_cursor.c. */
#ifndef POD_AIM_CURSOR_H
#define POD_AIM_CURSOR_H

#include "resolve_attack.h"              /* struct TargetSel */

struct Player *AimCycleTarget(int16_t step, struct Player *aimer);
void BuildAimTargetList(struct Player *aimer);
void AimCursor(struct Player *aimer, int16_t range, int16_t mode, int16_t square_ok, int16_t combatant_ok,
               uint8_t *done, struct TargetSel *sel);
int8_t AiPickTarget(struct Player *pl, int16_t range, int16_t retry_any, int16_t force_new,
                  int16_t same_side_ok);
int8_t GodsIntervene(void);

#endif

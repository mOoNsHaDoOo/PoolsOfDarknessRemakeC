/* target_menu.h - module m1a40a ($1A40A-$1AA22): choosing a target on
 * the combat map with the cursor.
 * Hand-written interface of src/target_menu.c. */
#ifndef POD_TARGET_MENU_H
#define POD_TARGET_MENU_H

#include "pod_shared.h"

#include "resolve_attack.h"              /* struct TargetSel */


void AimSelectTarget(struct Player *aimer, struct Player *target, int16_t mode, int8_t *done,
                     struct TargetSel *sel);
void TargetMenu(struct Player *aimer, struct Player *start, int16_t range, int16_t attacking,
                int16_t square_ok, int16_t combatant_ok, uint8_t *can_target, uint8_t *chosen,
                struct TargetSel *sel, int16_t unused1, int16_t unused2);

/* AimSelectTarget mode */
#define AIM_FOR_SPELL    0
#define AIM_FOR_ATTACK   1

/* entries of the manual targeting menu (TargetMenu) */
#define MANUAL_TARGET    0
#define MANUAL_CENTER    1
#define MANUAL_EXIT      2

#endif

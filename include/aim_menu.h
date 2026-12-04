/* aim_menu.h - module m19f24 ($19F24-$1A40A): backstab, missiles on the
 * map, strength and speed of a side, attacking an ally, the aiming menu.
 * Hand-written interface of src/aim_menu.c. */
#ifndef POD_AIM_MENU_H
#define POD_AIM_MENU_H

int8_t IsBackstab(struct Player *attacker, struct Player *defender);
void ShowMissileAttack(struct Player *attacker, struct Player *defender, struct Item *missile);
void ComputeEnemyStrength(void);
int8_t SideMaxMovement(struct Player *pl);
int8_t ConfirmAttack(struct Player *attacker, struct Player *target);
int8_t AimMenu(struct Player *aimer, struct Player *target, int16_t range, int16_t attacking,
             int16_t square_ok, int16_t combatant_ok, int16_t can_target, int16_t x, int16_t y);

/* entries of the aiming menu (AimMenu) */
#define AIM_NEXT     0
#define AIM_PREV     1
#define AIM_MANUAL   2
#define AIM_TARGET   3
#define AIM_CENTER   4
#define AIM_EXIT     5

#endif

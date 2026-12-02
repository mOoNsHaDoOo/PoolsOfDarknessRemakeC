/* ai_weapons.h - module m175ee ($175EE-$18334): weapons and spells chosen
 * by the computer, start of a combatant's turn, damage of an attack and
 * its messages.
 * Hand-written interface of src/ai_weapons.c. */
#ifndef POD_AI_WEAPONS_H
#define POD_AI_WEAPONS_H

int8_t AiRateWeapon(struct Player *pl, struct Item *weapon);
void AiReadyBestWeapon(struct Player *pl, struct Player *target);
void AiNextSpellCandidate(void);
void AiSortCombatSpells(uint16_t *list, struct Player *pl);
int8_t AiChooseSpell(struct Player *pl);
void AiUnusedHook(void);
void PrepareCombatTurn(struct Player *pl);
void AttackDamage(struct Player *attacker, struct Player *defender, int16_t attack);
void DealDamage(struct Player *attacker, struct Player *defender, int16_t kind, int16_t damage,
                int16_t shown_damage, int16_t hit);

/* DealDamage kind */
#define ATTACK_NORMAL       0
#define ATTACK_FROM_BEHIND  1
#define ATTACK_BACKSTAB     2
#define ATTACK_HELPLESS     3   /* slays a helpless target */

#endif

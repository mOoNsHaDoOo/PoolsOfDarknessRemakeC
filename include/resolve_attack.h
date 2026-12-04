/* resolve_attack.h - module m18e30 ($18E30-$19D44): an attack and its
 * blows, the facing of the combatants, and the choice of the targets of a
 * combat spell.
 * Hand-written interface of src/resolve_attack.c. */
#ifndef POD_RESOLVE_ATTACK_H
#define POD_RESOLVE_ATTACK_H

#include "pod_shared.h"


/* a target chosen on the combat map ($A bytes, cleared when none) */
struct TargetSel {
    struct Player *target;    /* +0 combatant aimed at (NULL: a square) */
    int16_t x;                   /* +4 square aimed at */
    int16_t y;                   /* +6 */
    int16_t unk8;                /* +8 */
};

int8_t FindUndead(struct Player *cleric, struct Player **found, int8_t *max_type);
void ResolveAttack(struct Player *attacker, struct Player *defender, int16_t from_behind,
                   uint8_t *done, struct Item *ammo);
void RecordAttack(struct Player *attacker, struct Player *defender);
void AttackTarget(struct Player *attacker, struct Player *defender, int16_t from_behind,
                  struct Item *ammo, uint8_t *done);
void RangePenalty(struct Player *attacker, struct Player *defender, uint8_t *armor_class);
int8_t AiSelectSpellTarget(struct TargetSel *sel, int8_t *side, struct Player **target,
                         uint8_t *spell, uint8_t *worth);
int8_t SelectSpellTarget(int16_t spell, int16_t ai, int16_t area, struct TargetSel *sel);
void ChooseCombatSpellTargets(int16_t spell, int16_t ai, uint8_t *ok);

#endif

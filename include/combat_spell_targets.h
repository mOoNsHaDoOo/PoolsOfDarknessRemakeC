/* combat_spell_targets.h - module m1b466 ($1B466-$1C450): aiming cursor,
 * the computer's choice of spells and their targets, paladin leadership,
 * monster rays.
 * Hand-written interface of src/combat_spell_targets.c. */
#ifndef POD_COMBAT_SPELL_TARGETS_H
#define POD_COMBAT_SPELL_TARGETS_H

#include "pod_shared.h"

/* where the computer casts an area spell (CombatSpellTargets) */
struct SpellAim {
    struct Player *target;              /* +$00: always cleared here */
    int16_t x;                          /* +$04: square on the combat map */
    int16_t y;                          /* +$06 */
};



/* TargetX (DATA $76C50): entry 0 is the target square of a spell
 * (TargetX, TargetY, ...), entries 1..AreaCount the combatants found by
 * FindInArea */
struct TargetEntry {
    uint8_t combatant;                  /* +$00: index in Combatants (entry 0: x) */
    uint8_t unused_01[3];               /* never read by the code */
};

/* AreaShapeHalfWidth (DATA $70D6C): half width of an area spell for each
 * row offset -3..3 of its centre, by radius 1..3 */
struct AreaShapeRow {
    int16_t half_width[3];
};

/* AreaTargetGrid (DATA $76E68) points to 37 x 37 words: worth of each
 * centre -18..18 around the centre of the spell */
struct AreaGridColumn {
    int16_t worth[37];
};

void StepAimCursor(int16_t dir);
void MoveAimCursorTo(int16_t mode, int16_t row, int16_t column);
int8_t AiSpellWorth(struct Player *pl, int16_t spell, int16_t side);
int8_t AiSpellTargetScore(struct Player *caster, int16_t spell);
int8_t CombatSpellTargets(int16_t spell, struct SpellAim *aim);
int8_t PaladinLeadershipRoll(struct Player *paladin);
void SetCombatControl(void);
void AnimateRay(int16_t missile, struct Player *target, struct Player *attacker);
void AiPickRayTarget(int16_t first, uint16_t *distance, struct Player *attacker, uint8_t *no_target);
void MonsterRayAttack(struct Player *monster);

#endif

/* feeblemind_gaze.c - module m25514 ($25514-$25684) of the original program.
 *
 * Effect handlers (see snakes_effect.c): invisibility to animals and the
 * gaze that confuses the mind.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint16_t DamageType;        /* $76AD2 kind of the damage */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
/* chooses the targets of a spell or special attack: kind, count, set to
 * non zero when a target was found */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *found);

extern __far char MsgGazes2[];          /* $2566C */
extern __far char MsgStaresBlankly[];   /* $25675 */

#define CREATURE_ANIMAL     0x45        /* creature_flags bits of animals */
#define GAZE_TARGET_KIND    0x44
#define MISSILE_GAZE        0x14
#define DMG_GAZE            0x10
#define SAVE_VS_SPELL       4
#define EF_MIND_PROTECTED   0x7e        /* the target's mind is protected */

/*
 * EffectInvisibleToAnimals   [$25514]
 * Note: the original tests the creature itself, not the attacker: an
 * animal that cannot see invisible has -4 to hit.
 */
void EffectInvisibleToAnimals(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Effect *found;

    if (!(uint8_t)removing && (pl->creature_flags & CREATURE_ANIMAL) &&
        !FindEffect(pl, EF_SEES_INVISIBLE, (uint8_t *)&found))
        HitRollValue -= 4;
}

/*
 * FeeblemindGaze   [$25554]
 * The creature gazes at an adjacent opponent it chooses: unless it saves
 * against spells or its mind is protected, the target is confused for
 * 1d10+2 rounds.
 */
void FeeblemindGaze(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t chosen;
    struct Effect *found;
    int8_t to_y, to_x, from_y, from_x;

    if ((uint8_t)removing)
        return;
    ChooseSpellTargetsHook(GAZE_TARGET_KIND, 1, &chosen);
    ActionTarget = FirstSpellTarget;
    if (!chosen || (uint8_t)CombatantDistance(pl, ActionTarget) >= 2)
        return;

    DamageType = DMG_GAZE;
    PlayerMessage(pl, (uint8_t *)MsgGazes2, 10, 0);
    LoadMissileFrames(MISSILE_GAZE);
    to_y = CombatantY(ActionTarget);
    to_x = CombatantX(ActionTarget);
    from_y = CombatantY(pl);
    from_x = CombatantX(pl);
    AnimateMissile(from_x, from_y, to_x, to_y, 4, 0x2d);
    if (!SavingThrow(ActionTarget, SAVE_VS_SPELL, 0) &&
        !FindEffect(ActionTarget, EF_MIND_PROTECTED, (uint8_t *)&found))
        ApplySpellEffect(ActionTarget, EF_CONFUSED, RollDice(1, 10) + 2, (int8_t)pl->combat_side,
                         1, 1, 0, (uint8_t *)MsgStaresBlankly);
}

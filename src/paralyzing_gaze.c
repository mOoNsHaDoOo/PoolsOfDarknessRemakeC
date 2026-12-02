/* paralyzing_gaze.c - module m2646a ($2646A-$26624) of the original program.
 *
 * Effect handler (see snakes_effect.c) of the gaze that paralyzes.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint16_t DamageType;        /* $76AD2 kind of the damage */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t  CombatMenuAnswered;  /* $75E29 a target was chosen */
/* chooses the targets of a spell or special attack: kind, count, set to
 * non zero when a target was found */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *found);

extern __far char MsgGazes3[];          /* $26604 */
extern __far char MsgReflectsIt2[];     /* $2660D */
extern __far char MsgParalyzed[];       /* $2661A */

#define GAZE_TARGET_KIND        0x0a
#define MISSILE_GAZE            0x14
#define DMG_GAZE                0x10
#define SAVE_VS_PETRIFY         1
#define EF_GAZE_REFLECTABLE     0x3b    /* the gazer's gaze can be reflected */
#define EF_REFLECTS_GAZE        0x48    /* the target reflects gazes */
#define EF_MIND_PROTECTED       0x7e

/* a missile from one creature to another on the combat map */
static void gaze_missile(struct Player *from, struct Player *to)
{
    int8_t to_y, to_x, from_y, from_x;

    to_y = CombatantY(to);
    to_x = CombatantX(to);
    from_y = CombatantY(from);
    from_x = CombatantX(from);
    AnimateMissile(from_x, from_y, to_x, to_y, 4, 0x2d);
}

/*
 * ParalyzingGaze   [$2646a]
 * The creature gazes at an opponent it chooses (the gaze may be
 * reflected back at it): the target is held for 10 rounds unless it
 * saves against petrification (+3) or is protected.
 */
void ParalyzingGaze(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Effect *found;
    int8_t resisted;

    if ((uint8_t)removing)
        return;
    ChooseSpellTargetsHook(GAZE_TARGET_KIND, 1, &CombatMenuAnswered);
    if (IsPartySide(pl) != FirstSpellTarget->combat_side)
        CombatMenuAnswered = 0;
    if (!CombatMenuAnswered)
        return;

    DamageType = DMG_GAZE;
    ActionTarget = FirstSpellTarget;
    PlayerMessage(pl, (uint8_t *)MsgGazes3, 10, 0);
    LoadMissileFrames(MISSILE_GAZE);
    gaze_missile(pl, ActionTarget);
    if (FindEffect(pl, EF_GAZE_REFLECTABLE, (uint8_t *)&found) &&
        FindEffect(ActionTarget, EF_REFLECTS_GAZE, (uint8_t *)&found)) {
        PlayerMessage(ActionTarget, (uint8_t *)MsgReflectsIt2, 12, 0);
        gaze_missile(ActionTarget, pl);
        ActionTarget = pl;
    }
    resisted = SavingThrow(ActionTarget, SAVE_VS_PETRIFY, 3) ||
               FindEffect(ActionTarget, EF_MIND_PROTECTED, (uint8_t *)&found);
    ApplySpellEffect(ActionTarget, EF_HELD, 10, 12, 0, 1, resisted, (uint8_t *)MsgParalyzed);
}

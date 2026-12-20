/* paralyzing_gaze.c - module m2646a ($2646A-$26624) of the original program.
 *
 * Effect handler (see snakes_effect.c) of the gaze that paralyzes.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* ParalyzingGaze chooses its target through ChooseSpellTargetsHook
 * (pod_vars.h): spell, count, and a flag set to non zero when a target
 * was found */

extern __far char MsgGazes3[];          /* $26604 */
extern __far char MsgReflectsIt2[];     /* $2660D */
extern __far char MsgParalyzed[];       /* $2661A */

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
    /* one target, as charm person */
    ChooseSpellTargetsHook(SP_CHARM_PERSON, 1, &CombatMenuAnswered);
    if (IsPartySide(pl) != FirstSpellTarget->combat_side)
        CombatMenuAnswered = 0;
    if (!CombatMenuAnswered)
        return;

    DamageType = DMG_GAZE;
    ActionTarget = FirstSpellTarget;
    PlayerMessage(pl, MsgGazes3, PANEL_MESSAGE_ROW, 0);
    LoadMissileFrames(MISSILE_LIGHTNING);
    gaze_missile(pl, ActionTarget);
    if (FindEffect(pl, EF_GAZE_REFLECTABLE, &found) &&
        FindEffect(ActionTarget, EF_REFLECTS_GAZE, &found)) {
        PlayerMessage(ActionTarget, MsgReflectsIt2, 12, 0);
        gaze_missile(ActionTarget, pl);
        ActionTarget = pl;
    }
    resisted = SavingThrow(ActionTarget, SAVE_VS_PETRIFY, 3) ||
               FindEffect(ActionTarget, EF_GAZE_IMMUNE, &found);
    ApplySpellEffect(ActionTarget, EF_HELD, 10, 12, 0, SAVE_NEGATES, resisted, MsgParalyzed);
}

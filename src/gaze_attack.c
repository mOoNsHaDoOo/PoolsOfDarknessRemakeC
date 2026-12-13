/* gaze_attack.c - module m44AD6 ($44AD6-$44B98) of the original program.
 *
 * A monster's gaze in combat: works like spell number 10 cast at the
 * chosen target.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgGazes4[];            /* $44B92 */

/*
 * GazeAttack   [$44ad6]
 * The monster's gaze: chooses a target as for charm person (nothing
 * without one), shows a ray from the monster to it and charms it with
 * the charm person handler, as an area spell with DamageType gaze.
 */
void GazeAttack(struct Player *monster)
{
    uint8_t chosen;
    uint8_t dir;
    int8_t x, y;

    (*ChooseSpellTargetsHook)(SP_CHARM_PERSON, 1, &chosen);
    if (!chosen)
        return;
    AreaSpell = 1;
    DamageType = DMG_GAZE;
    PlayerMessage(monster, MsgGazes4, PANEL_MESSAGE_ROW, 1);
    dir = DirectionToward(monster, FirstSpellTarget);
    CenterOnCombatant(monster, dir, 1, 0);
    LoadMissileFrames(MISSILE_RAY);
    y = CombatantY(monster);
    x = CombatantX(monster);
    AnimateMissile(x, y, TargetX, TargetY, 4, 50);
    CastingSpell = SP_CHARM_PERSON;            /* the gaze charms */
    (*SpellHandlers[SP_CHARM_PERSON])();
    AreaSpell = 0;
}

/* gaze_attack.c - module m44AD6 ($44AD6-$44B98) of the original program.
 *
 * A monster's gaze in combat: works like spell number 10 cast at the
 * chosen target.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define GAZE_SPELL         10     /* spell whose handler does the gaze */
#define DAMAGE_GAZE        0x10   /* DamageType */
#define MISSILE_GAZE       0x13

extern uint8_t AreaSpell;
extern uint16_t DamageType;
extern int8_t TargetX, TargetY;            /* $76C50 aimed square */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *chosen);

extern __far char MsgGazes4[];            /* $44B92 */

/*
 * GazeAttack   [$44ad6]
 */
void GazeAttack(struct Player *monster)
{
    uint8_t chosen;
    uint8_t dir;
    int8_t x, y;

    (*ChooseSpellTargetsHook)(10, 1, &chosen);
    if (!chosen)
        return;
    AreaSpell = 1;
    DamageType = DAMAGE_GAZE;
    PlayerMessage(monster, (uint8_t *)MsgGazes4, 10, 1);
    dir = DirectionToward(monster, FirstSpellTarget);
    CenterOnCombatant(monster, dir, 1, 0);
    LoadMissileFrames(MISSILE_GAZE);
    y = CombatantY(monster);
    x = CombatantX(monster);
    AnimateMissile(x, y, TargetX, TargetY, 4, 50);
    CastingSpell = GAZE_SPELL;
    (*SpellHandlers[GAZE_SPELL])();
    AreaSpell = 0;
}

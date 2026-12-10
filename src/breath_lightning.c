/* breath_lightning.c - module m449C8 ($449C8-$44AD6) of the original program.
 *
 * Lightning breath in combat (blue dragons): a bolt towards the target.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DMG_BREATH_LIGHTNING (DMG_BREATH | DMG_ELECTRICITY)  /* DamageType */
#define SOUND_LIGHTNING      9

extern __far char MsgBreathesLightning[]; /* $44AC2 */

/*
 * BreathLightning   [$449c8]
 * Three uses (set before the first round or when the count is wrong);
 * the bolt does the monster's maximum hit points of damage.
 */
void BreathLightning(struct Player *monster, struct Effect *breath)
{
    int8_t x, y;
    uint8_t dir;

    if (!CombatRound || breath->param > MAX_USES)
        breath->param = MAX_USES;
    if (breath->param == 0)
        return;
    DamageType = DMG_BREATH_LIGHTNING;
    x = CombatantX(monster);
    y = CombatantY(monster);
    (*ChooseSpellTargetsHook)(0x33, 1, &TargetsChosen);
    if (!TargetsChosen)
        return;
    PlayerMessage(monster, MsgBreathesLightning, 10, 1);
    dir = DirectionToward(monster, FirstSpellTarget);
    ShowCombatantPanel(monster);
    CenterOnCombatant(monster, dir, 1, 0);
    PlaySound(SOUND_LIGHTNING);
    LoadMissileFrames(MISSILE_LIGHTNING);
    AnimateMissile(x, y, TargetX, TargetY, 4, 50);
    LightningBoltPath(9, monster->hp_max, 0);
    breath->param--;
    ResetCombatTurn(monster);
}

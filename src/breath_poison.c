/* breath_poison.c - module m4482C ($4482C-$449C8) of the original program.
 *
 * Poison breath in combat (green dragons and the like): a cone towards
 * the target; the breath is an effect whose parameter counts the uses.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define MAX_USES           3
#define DAMAGE_POISON      0x20   /* DamageType */
#define SAVE_VS_BREATH     3
#define MISSILE_BREATH     0x13

extern uint8_t AreaSpell;
extern uint16_t DamageType;
extern uint8_t CombatRound;                /* 0 before the first round */
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */
extern int8_t TargetX, TargetY;            /* $76C50 aimed square */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *chosen);

extern __far char MsgBreathesPoison[];   /* $449B8 */

/*
 * BreathPoison   [$4482c]
 * The monster gets three uses before the first round.  Damage: its
 * maximum hit points, half on a saving throw.
 */
void BreathPoison(struct Player *monster, struct Effect *breath)
{
    struct Player *target;
    int8_t x, y, tx, ty;
    uint8_t dir, i;
    int8_t saved;
    uint8_t chosen;

    AreaSpell = 1;
    if (!CombatRound)
        breath->param = MAX_USES;
    if (breath->param != 0) {
        x = CombatantX(monster);
        y = CombatantY(monster);
        (*ChooseSpellTargetsHook)(0x82, 1, &chosen);
        if (chosen) {
            FindConeTargets(x, y, TargetX, TargetY, 0xff, 3);
            if (SpellTargetCount != 0) {
                DamageType = DAMAGE_POISON;
                PlayerMessage(monster, (uint8_t *)MsgBreathesPoison, 10, 1);
                dir = DirectionToward(monster, FirstSpellTarget);
                ShowCombatantPanel(monster);
                CenterOnCombatant(monster, dir, 1, 0);
                LoadMissileFrames(MISSILE_BREATH);
                ty = CombatantY(FirstSpellTarget);
                tx = CombatantX(FirstSpellTarget);
                y = CombatantY(monster);
                x = CombatantX(monster);
                AnimateMissile(x, y, tx, ty, 1, 30);
                for (i = 1; i <= SpellTargetCount; i++) {
                    target = SpellTargets[i];
                    if (target == NULL)
                        continue;
                    saved = SavingThrow(target, SAVE_VS_BREATH, 0);
                    DamagePlayer(target, monster->hp_max, 2, saved);
                }
                breath->param--;
                ResetCombatTurn(monster);
            }
        }
    }
    AreaSpell = 0;
}

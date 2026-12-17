/* breath_weapon.c - module m44370 ($44370-$445EA) of the original program.
 *
 * Dragon breath in combat: fire (also in a stronger form), cold
 * or acid, in a cone towards the target.  The breath is an effect on the
 * monster whose parameter counts the uses left.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DMG_BREATH_FIRE    (DMG_BREATH | DMG_FIRE)   /* DamageType */
#define DMG_BREATH_COLD    (DMG_BREATH | DMG_COLD)

extern __far char MsgFire[];             /* $445CE */
extern __far char MsgCold[];             /* $445D3 */
extern __far char MsgAcid[];             /* $445D8 */
extern __far char MsgBreathes[];         /* $445DD format: breathes <kind> */

/*
 * BreathWeapon   [$44370]
 * Before the first round (and if the count is wrong) the monster gets its
 * three uses.  Every target must be on the side IsPartySide() names, else
 * the breath is not used.  Damage: the monster's maximum hit points (12 +
 * 24d10 for the great fire breath), half on a saving throw.
 * For any other effect type the original leaves the cone size (registers
 * D3/D4, as the caller left them), the damage kind and its name unset; the
 * cone size is read the same way here.
 */
void BreathWeapon(struct Player *monster, struct Effect *breath)
{
    uint8_t cone_spread = (uint8_t)__builtin_getreg(REG_D3);
    uint8_t cone_length = (uint8_t)__builtin_getreg(REG_D4);
    struct Player *target;
    int16_t damage;
    int8_t x, y;
    int8_t saved;
    uint8_t dir;
    uint8_t i;
    char breath_name[21];
    char *text;
    int8_t tx, ty;

    AreaSpell = 1;
    if (!CombatRound || breath->param > MAX_USES)
        breath->param = MAX_USES;
    if (breath->param == 0) {
        AreaSpell = 0;
        return;
    }

    damage = monster->hp_max;
    switch (breath->type) {
    case EF_BREATH_GREAT_FIRE:
    case EF_BREATH_FIRE:
        DamageType = DMG_BREATH_FIRE;
        cone_spread = 3;
        cone_length = 9;
        strcpy(breath_name, MsgFire);
        if (breath->type == EF_BREATH_GREAT_FIRE)
            damage = RollDamageDice(24, 10) + 12;
        break;
    case EF_BREATH_COLD:
        DamageType = DMG_BREATH_COLD;
        cone_spread = 3;
        cone_length = 7;
        strcpy(breath_name, MsgCold);
        break;
    case EF_BREATH_ACID:
        DamageType = DMG_BREATH;
        cone_spread = 1;
        cone_length = 6;
        strcpy(breath_name, MsgAcid);
        break;
    }

    x = CombatantX(monster);
    y = CombatantY(monster);
    (*ChooseSpellTargetsHook)(SP_HOLD_PERSON, 1, &TargetsChosen);
    if (TargetsChosen) {
        FindConeTargets(x, y, TargetX, TargetY, cone_spread, cone_length);
        for (i = 1; i <= SpellTargetCount; i++) {
            if ((uint8_t)IsPartySide(monster) != SpellTargets[i]->combat_side)
                TargetsChosen = 0;
        }
        if (SpellTargetCount != 0 && TargetsChosen) {
            text = FormatText(MsgBreathes, breath_name);
            PlayerMessage(monster, text, PANEL_MESSAGE_ROW, 1);
            dir = DirectionToward(monster, FirstSpellTarget);
            ShowCombatantPanel(monster);
            CenterOnCombatant(monster, dir, 1, 0);
            LoadMissileFrames(MISSILE_RAY);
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
                DamagePlayer(target, damage, SAVE_HALVES, saved);
            }
            breath->param--;
            ResetCombatTurn(monster);
        }
    }
    AreaSpell = 0;
}

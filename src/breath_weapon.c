/* breath_weapon.c - module m44370 ($44370-$445EA) of the original program.
 *
 * Dragon breath in combat: fire (also as the stronger "great" fire), cold
 * or acid, in a cone towards the target.  The breath is an effect on the
 * monster whose parameter counts the uses left.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* effect types of the breath weapons */
#define BREATH_FIRE        0x53
#define BREATH_FIRE2       0x54
#define BREATH_COLD        0x55
#define BREATH_ACID        0x60
#define MAX_USES           3

#define DAMAGE_FIRE        0x21   /* DamageType */
#define DAMAGE_COLD        0x22
#define DAMAGE_ACID        0x20
#define SAVE_VS_BREATH     3
#define MISSILE_BREATH     0x13

extern uint8_t AreaSpell;
extern uint16_t DamageType;
extern uint8_t CombatRound;                /* $75E1C 0 before the first round */
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */
extern int8_t TargetX, TargetY;            /* $76C50 aimed square */
extern uint8_t CombatMenuAnswered;
#define TargetsChosen  CombatMenuAnswered         /* $75E29 the target choice was not cancelled */
/* chooses the targets of an attack (AI or player) */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *chosen);

/* SAS/C builtin: value of a register (here: as the caller left it) */
extern long __builtin_getreg(int);
#define REG_D3  3
#define REG_D4  4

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
    uint8_t cone_a = (uint8_t)__builtin_getreg(REG_D3);
    uint8_t cone_b = (uint8_t)__builtin_getreg(REG_D4);
    struct Player *target;
    int16_t damage;
    int8_t x, y;
    int8_t saved;
    uint8_t dir;
    uint8_t i;
    char kind[21];
    uint8_t *text;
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
    case BREATH_FIRE:
    case BREATH_FIRE2:
        DamageType = DAMAGE_FIRE;
        cone_a = 3;
        cone_b = 9;
        strcpy(kind, MsgFire);
        if (breath->type == BREATH_FIRE)
            damage = RollDamageDice(24, 10) + 12;
        break;
    case BREATH_COLD:
        DamageType = DAMAGE_COLD;
        cone_a = 3;
        cone_b = 7;
        strcpy(kind, MsgCold);
        break;
    case BREATH_ACID:
        DamageType = DAMAGE_ACID;
        cone_a = 1;
        cone_b = 6;
        strcpy(kind, MsgAcid);
        break;
    }

    x = CombatantX(monster);
    y = CombatantY(monster);
    (*ChooseSpellTargetsHook)(0x17, 1, &TargetsChosen);
    if (TargetsChosen) {
        FindConeTargets(x, y, TargetX, TargetY, cone_a, cone_b);
        for (i = 1; i <= SpellTargetCount; i++) {
            if ((uint8_t)IsPartySide(monster) != SpellTargets[i]->combat_side)
                TargetsChosen = 0;
        }
        if (SpellTargetCount != 0 && TargetsChosen) {
            text = (uint8_t *)FormatText((int32_t)MsgBreathes, kind);
            PlayerMessage(monster, text, 10, 1);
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
                DamagePlayer(target, damage, 2, saved);
            }
            breath->param--;
            ResetCombatTurn(monster);
        }
    }
    AreaSpell = 0;
}

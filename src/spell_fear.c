/* spell_fear.c - module m428b6 ($428B6-$429E8) of the original program.
 *
 * Fear (in combat): the combatants in a cone in front of the caster flee,
 * unless they save.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_FEAR      0x54
#define SAVE_VS_SPELL   4       /* index of Player.saving_throw */
#define CONTROL_NPC     0x80    /* Player.control: computer controlled */
#define CONTROL_FLEEING 0xb3    /* Player.control given to a frightened character */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 */
extern uint8_t GameMode;                /* $75B12 */
extern int8_t TargetX, TargetY;         /* $76C50/1 cell aimed at */
extern __far char MsgFleesInTerror[];   /* $429CA */
extern __far char MsgFearUnaffected[];  /* $429DA */

/*
 * SpellFear   [$428b6]
 * A frightened character is left to the computer: he flees and forgets
 * his target.
 */
void SpellFear(void)
{
    Player *caster;
    Player *target;
    Effect *found;
    int8_t x, y;
    uint8_t i;

    AreaSpell = 1;
    if (GameMode != GM_COMBAT)
        return;
    caster = CurrentPlayer;
    y = CombatantY(caster);
    x = CombatantX(caster);
    FindConeTargets(x, y, TargetX, TargetY, 3, 6);
    for (i = 1; i <= SpellTargetCount; i++) {
        target = SpellTargets[i];
        if (SavingThrow(target, SAVE_VS_SPELL, 0)) {
            PlayerMessage(target, (uint8_t *)MsgFearUnaffected, 10, 1);
            continue;
        }
        ApplySpellEffect(target, EF_FRIGHTENED, SpellDuration(SPELL_FEAR), 0, 1, 1, 0,
                         (uint8_t *)MsgFleesInTerror);
        if (FindEffect(target, EF_FRIGHTENED, (uint8_t *)&found)) {
            target->turn->forced_flee = 1;
            target->auto_control = 1;
            if (!(target->control & CONTROL_NPC))
                target->control = CONTROL_FLEEING;
            target->turn->target = NULL;
        }
    }
    AreaSpell = 0;
}

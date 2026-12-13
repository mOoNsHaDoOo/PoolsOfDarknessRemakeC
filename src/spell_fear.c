/* spell_fear.c - module m428b6 ($428B6-$429E8) of the original program.
 *
 * Fear (in combat): the combatants in a cone in front of the caster flee,
 * unless they save.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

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
            PlayerMessage(target, MsgFearUnaffected, PANEL_MESSAGE_ROW, 1);
            continue;
        }
        ApplySpellEffect(target, EF_FRIGHTENED, SpellDuration(SP_FEAR), 0, 1, 1, 0,
                         MsgFleesInTerror);
        if (FindEffect(target, EF_FRIGHTENED, &found)) {
            target->turn->forced_flee = 1;
            target->auto_control = 1;
            if (!(target->control & CONTROL_NPC))
                target->control = CONTROL_CHARMED;
            target->turn->target = NULL;
        }
    }
    AreaSpell = 0;
}

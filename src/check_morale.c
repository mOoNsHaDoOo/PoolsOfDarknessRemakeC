/* check_morale.c - module m1747c ($1747C-$175EE) of the original program.
 *
 * Morale of a combatant: one forced to flee (fear) runs away; a combatant
 * under computer control (CONTROL_NPC) loses heart when it is badly hurt
 * and, for a monster, its side is weak too (one of the party's side needs
 * only the first condition); it then runs away, or surrenders when it
 * cannot outrun the enemy (only if it is clever enough to surrender).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgForcedToFlee[];    /* $175D0 */
extern __far char MsgSurrenders[];      /* $175E2 */

#define LEAVE_SURRENDER   4     /* LeaveCombat: the combatant surrenders */
#define MIN_INT_SURRENDER 6     /* intelligence needed to surrender */

/*
 * CheckMorale   [$1747c]
 * The morale of a combatant (monster_morale of the Krynn games).
 * Sets mon->turn->fleeing when the combatant runs away.  Returns the
 * result of ResetCombatTurn when it surrenders, otherwise 0.  The Krynn
 * games count a morale above $66 (low bits of the control) as 0 (only the
 * strength of the side is tested); here it is kept, and such a combatant
 * never runs away for its own wounds.  A combatant without maximum hit
 * points would divide by 0, as in the Krynn games.
 */
int8_t CheckMorale(struct Player *mon)
{
    int8_t result = 0;
    uint8_t enemy_movement;

    mon->turn->fleeing = 0;
    if (mon->turn->forced_flee) {
        mon->turn->fleeing = 1;
        PlayerMessage(mon, MsgForcedToFlee, PANEL_MESSAGE_ROW, 1);
        return result;
    }
    if (!(mon->control & CONTROL_NPC))
        return result;

    /* its own morale against the hit points it has lost (in %) */
    MoraleValue = (uint8_t)((mon->control & 0x7f) * 2);
    TriggerEvent(EVENT_MORALE, &mon);
    if (100 - (int16_t)(mon->hp * 100) / (int16_t)mon->hp_max <= (int16_t)MoraleValue &&
        MoraleValue != 0)
        return result;

    /* the strength of its side against the monsters' morale of the area */
    MoraleValue = EnemyStrength;
    TriggerEvent(EVENT_MORALE, &mon);
    if (100 - (int16_t)GameVars->monster_morale <= (int16_t)MoraleValue &&
        MoraleValue != 0 && mon->combat_side != SIDE_PARTY)
        return result;

    enemy_movement = SideMaxMovement(mon);
    if ((uint8_t)ComputeMovement(mon) / 2 >= enemy_movement) {
        mon->turn->fleeing = 1;
    } else if (mon->ability[AB_INT].current >= MIN_INT_SURRENDER) {
        LeaveCombat(mon, LEAVE_SURRENDER, MsgSurrenders);
        result = ResetCombatTurn(mon);
    }
    return result;
}

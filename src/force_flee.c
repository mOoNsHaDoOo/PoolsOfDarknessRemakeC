/* force_flee.c - module m1747c ($1747C-$175EE) of the original program.
 *
 * Morale of a combatant: one forced to flee (fear) runs away; a combatant
 * under computer control may lose heart when badly hurt or when its side
 * is weak, and then runs away, or surrenders when it cannot outrun the
 * enemy (only if it is clever enough to surrender).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t MoraleValue;                 /* $76961 morale value checked (scripts may change it) */
extern uint8_t EnemyStrength;             /* $76962 strength of the side (ComputeEnemyStrength) */

extern __far char MsgForcedToFlee[];    /* $175D0 */
extern __far char MsgSurrenders[];      /* $175E2 */

#define EVENT_MORALE      0x11  /* TriggerEvent: a morale check is made */
#define CONTROL_AI        0x80  /* Player.control: moved by the computer */
#define LEAVE_SURRENDER   4     /* LeaveCombat: the combatant surrenders */
#define MIN_INT_SURRENDER 6     /* intelligence needed to surrender */

/*
 * ForceFlee   [$1747c]
 * Sets mon->turn->fleeing when the combatant runs away.  Returns the
 * result of ResetCombatTurn when it surrenders, otherwise 0.
 */
int8_t ForceFlee(struct Player *mon)
{
    int8_t result = 0;
    uint8_t side_movement;

    mon->turn->fleeing = 0;
    if (mon->turn->forced_flee) {
        mon->turn->fleeing = 1;
        PlayerMessage(mon, (uint8_t *)MsgForcedToFlee, 10, 1);
        return result;
    }
    if (!(mon->control & CONTROL_AI))
        return result;

    /* its own morale against the hit points it has lost (in %) */
    MoraleValue = (uint8_t)((mon->control & 0x7f) * 2);
    TriggerEvent(EVENT_MORALE, (uint8_t *)&mon);
    if (100 - (int16_t)(mon->hp * 100) / (int16_t)mon->hp_max <= (int16_t)MoraleValue &&
        MoraleValue != 0)
        return result;

    /* the strength of its side against the monsters' morale of the area */
    MoraleValue = EnemyStrength;
    TriggerEvent(EVENT_MORALE, (uint8_t *)&mon);
    if (100 - (int16_t)GameVars->monster_morale <= (int16_t)MoraleValue &&
        MoraleValue != 0 && mon->combat_side != 0)
        return result;

    side_movement = SideMaxMovement(mon);
    if ((uint8_t)ComputeMovement(mon) / 2 >= side_movement) {
        mon->turn->fleeing = 1;
    } else if (mon->ability[AB_INT].current >= MIN_INT_SURRENDER) {
        LeaveCombat(mon, LEAVE_SURRENDER, (int32_t)MsgSurrenders);
        result = ResetCombatTurn(mon);
    }
    return result;
}

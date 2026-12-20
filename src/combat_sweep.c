/* combat_sweep.c - module m1c4d2 ($1C4D2-$1C62C) of the original program.
 *
 * Sweep attacks: a fighter with sweep attacks left, attacking a monster
 * of less than one hit die next to him, attacks all the weak monsters
 * around him at once.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"



extern __far char MsgSweeps[];          /* $1C624 */

/* the i-th (1-based) combatant found by FindSweepTargets */
#define SWEEP_TARGET(i)  (Combatants.combatant[NEAR_INDEX(i) - 1])

/*
 * CombatSweep   [$1c4d2]
 * The attacker sweeps when he has sweep attacks left, the target has no
 * hit dice and stands next to him, and there are more such weak monsters
 * around than the attacks he made.  The target is moved to the front of
 * the list; each weak monster gets one attack, as many as the sweep
 * attacks allow.  Returns 1 when he swept.
 */
int8_t CombatSweep(Player *attacker, Player *target)
{
    int8_t swept = 0;
    uint8_t count, weak, i;
#ifdef POD_FIX_BUGS
    uint8_t target_pos = 0;       /* 0: the target is not in the list */
#else
    uint8_t target_pos;           /* not set if the target is not in the list
                                   * (sic: a weak target of the attacker's own
                                   * side; then the index is written to a stray
                                   * byte around NearCombatants) */
#endif
    Player *pl;

    if (attacker->attacks[0] >= attacker->turn->sweep_attacks ||
        target->highest_level != 0)
        return swept;
    if (CombatantDistance(attacker, target) != 1)
        return swept;

    count = FindSweepTargets(attacker, 1);
    weak = 0;
    for (i = 1; i <= count; i++) {
        pl = SWEEP_TARGET(i);
        if (pl == target)
            target_pos = i;
        if (pl->highest_level == 0)
            weak++;
    }
#ifdef POD_FIX_BUGS
    /* fix: no sweep when the target is not one of the swept combatants
     * (a creature of the attacker's own side), whose position is unset */
    if (target_pos == 0)
        return swept;
#endif
    if (weak <= attacker->attacks[0])
        return swept;

    if (weak > attacker->turn->sweep_attacks)
        weak = attacker->turn->sweep_attacks;
    PlayerMessage(attacker, MsgSweeps, PANEL_MESSAGE_ROW, 1);
    if (SWEEP_TARGET(1) != target) {
        NEAR_INDEX(target_pos) = NEAR_INDEX(1);
        NEAR_INDEX(1) = (uint8_t)CombatantIndex(target);
    }
    for (i = 1; i <= count; i++) {
        if (weak == 0 || SWEEP_TARGET(i)->highest_level != 0)
            continue;
        pl = SWEEP_TARGET(i);
        RecordAttack(attacker, pl);
        attacker->attacks[0] = 1;
        AttackTarget(attacker, pl, 0, NULL, &IgnoredTurnEnd);
        weak--;
    }
    swept = 1;
    return swept;
}

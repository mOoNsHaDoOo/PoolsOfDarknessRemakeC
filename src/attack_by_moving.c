/* attack_by_moving.c - module m146a4 ($146A4-$14722) of the original
 * program.
 *
 * A combatant moving into an enemy attacks him in melee (not with a
 * missile weapon that cannot be thrown).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgNotWithThatWeapon[]; /* $1470C */

/*
 * AttackByMoving   [$146a4]
 * After confirming the attack (on a creature that is not hostile) the
 * target is recorded and attacked; *done tells whether the turn is over.
 * The Krynn games try a sweep (CombatSweep) before the attack; Pools of
 * Darkness has lost the call with the sweep attacks (see
 * PrepareCombatTurn).
 */
void AttackByMoving(struct Player *attacker, struct Player *target, uint8_t *done)
{
    if (HasRangedWeapon(attacker) && !IsThrowingWeaponReadied(attacker)) {
        ShowStatus(MsgNotWithThatWeapon);
        return;
    }
    if (ConfirmAttack(attacker, target)) {
        attacker->turn->target = target;
#ifdef POD_FIX_BUGS
        /* fix: with the sweep attacks set again (PrepareCombatTurn), a
         * fighter sweeps the weak creatures around, as in the Krynn games */
        if (CombatSweep(attacker, target)) {
            *done = 1;
            return;
        }
#endif
        RecordAttack(attacker, target);
        AttackTarget(attacker, target, 0, NULL, done);
    }
}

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
 */
void AttackByMoving(struct Player *attacker, struct Player *target, uint8_t *done)
{
    if (HasRangedWeapon(attacker) && !IsThrowingWeaponReadied(attacker)) {
        ShowStatus((int32_t)MsgNotWithThatWeapon);
        return;
    }
    if (ConfirmAttack(attacker, target)) {
        attacker->turn->target = target;
        RecordAttack(attacker, target);
        AttackTarget(attacker, target, 0, NULL, (int32_t)done);
    }
}

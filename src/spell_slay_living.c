/* spell_slay_living.c - module m42584 ($42584-$42648) of the original program.
 *
 * Slay living: death, or 2d8+1 damage with a saving throw.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsSlain2[];         /* $42630 */
extern __far char MsgSlayUnaffected[];  /* $42639 */

/*
 * SpellSlayLiving   [$42584]
 * The event of the target may stop the spell.  A target that fails the
 * saving throw dies, unless it has any creature_flags2 bit set; otherwise
 * it takes 2d8 + 1 damage of type 8 (DMG_MAGIC).
 */
void SpellSlayLiving(void)
{
    Player *target = FirstSpellTarget;

    DamageType = DMG_DEATH;
    DamageAmount = 0x43;
    TriggerEvent(EVENT_SPELL_REACHES, &target);
    if (DamageAmount == 0) {
        PlayerMessage(target, MsgSlayUnaffected, PANEL_MESSAGE_ROW, 1);
        return;
    }
    if (!SavingThrow(target, SAVE_VS_SPELL, 0) && target->creature_flags2 == 0) {
        KnockOut(target, STATUS_DEAD, MsgIsSlain2);
    } else {
        DamageType = DMG_MAGIC;
        DamagePlayer(target, RollDamageDice(2, 8) + 1, 0, 0);
    }
}

/* spell_slay_living.c - module m42584 ($42584-$42648) of the original program.
 *
 * Slay living: death, or 2d8+1 damage with a saving throw.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define SAVE_VS_SPELL     4     /* index of Player.saving_throw */
#define EVENT_ATTACKED    9     /* TriggerEvent: the target is attacked */

extern int16_t DamageType;              /* $76AD2 */
extern int16_t DamageAmount;            /* $76AD0 the event may set it to 0 */

extern __far char MsgIsSlain2[];         /* $42630 */
extern __far char MsgSlayUnaffected[];  /* $42639 */

/*
 * SpellSlayLiving   [$42584]
 * The event of the target may stop the spell.  A target that fails the
 * saving throw dies, unless it has creature flags (2); otherwise damage
 * type 8.
 */
void SpellSlayLiving(void)
{
    Player *target = FirstSpellTarget;

    DamageType = 0x40;
    DamageAmount = 0x43;
    TriggerEvent(EVENT_ATTACKED, (uint8_t *)&target);
    if (DamageAmount == 0) {
        PlayerMessage(target, (uint8_t *)MsgSlayUnaffected, 10, 1);
        return;
    }
    if (!SavingThrow(target, SAVE_VS_SPELL, 0) && target->creature_flags2 == 0) {
        KnockOut(target, STATUS_DEAD, (int32_t)MsgIsSlain2);
    } else {
        DamageType = 8;
        DamagePlayer(target, RollDamageDice(2, 8) + 1, 0, 0);
    }
}

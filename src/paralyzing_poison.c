/* paralyzing_poison.c - module m23efa ($23EFA-$23FAE) of the original
 * program.
 *
 * Creatures immune to some kinds of damage, and the paralyzing poison of
 * a monster's attack.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint16_t DamageAmount;              /* $76AD0 */
extern uint16_t DamageType;                /* $76AD2 */
extern uint8_t IncomingEffect;            /* $77702 */
extern Player *ActionTarget;            /* $77918 */

extern __far char MsgParalyzedByPoison[];  /* $23F9A */

/* DamageType bits and the Player.creature_flags2 bits that resist them */
#define DAMAGE_POISON           0x80
#define DAMAGE_40               0x40
#define CREATURE2_NO_POISON     0x10
#define CREATURE2_NO_40         0x08

#define SAVE_NEGATES            1       /* ApplySpellEffect: a save avoids it */

/*
 * CheckDamageTypeImmunity   [$23efa]
 * Poison (and damage type $40) does nothing to creatures immune to it:
 * the damage and the incoming effect are cancelled.
 */
void CheckDamageTypeImmunity(uint8_t *target)
{
    struct Player *pl = (struct Player *)target;
    int8_t immune = 0;

    if ((DamageType & DAMAGE_POISON) && (pl->creature_flags2 & CREATURE2_NO_POISON))
        immune = 1;
    if ((DamageType & DAMAGE_40) && (pl->creature_flags2 & CREATURE2_NO_40))
        immune = 1;
    if (immune) {
        DamageAmount = 0;
        IncomingEffect = 0;
    }
}

/*
 * ParalyzingPoison   [$23f46]
 * The target of the attacker is held for 10 rounds unless he saves
 * (with bonus).  The second argument is not used.
 */
void ParalyzingPoison(Player *attacker, int16_t unused, int16_t bonus)
{
    int8_t saved;

    ActionTarget = attacker->turn->target;
    saved = SavingThrow(ActionTarget, 0, (int8_t)bonus);
    ApplySpellEffect(ActionTarget, EF_HELD, 10, 12, 0, SAVE_NEGATES, saved,
                     (uint8_t *)MsgParalyzedByPoison);
}

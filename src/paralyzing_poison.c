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
#include "pod_game.h"


extern __far char MsgParalyzedByPoison[];  /* $23F9A */


/*
 * CheckDamageTypeImmunity   [$23efa]
 * Poison (DMG_POISON) does nothing to a creature with
 * CREATURE2_NO_POISON, death magic (DMG_DEATH) nothing to one with
 * CREATURE2_NO_DEATH: the damage and the incoming effect are cancelled.
 */
void CheckDamageTypeImmunity(struct Player *pl)
{
    int8_t immune = 0;

    if ((DamageType & DMG_POISON) && (pl->creature_flags2 & CREATURE2_NO_POISON))
        immune = 1;
    if ((DamageType & DMG_DEATH) && (pl->creature_flags2 & CREATURE2_NO_DEATH))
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
                     MsgParalyzedByPoison);
}

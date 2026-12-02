/* avoid_missile.c - module m24be8 ($24BE8-$24C8A) of the original program.
 *
 * Protection against spells below level 8 (an effect handler, see
 * snakes_effect.c) and dodging missiles.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern int8_t  AttacksLeft;  /* $76ADC attacks left to the attacker this round */
extern __far char MsgAvoidsIt[];        /* $24C80 */

/*
 * EffectBlockSpellsBelow8   [$24be8]
 * Spells below level 8 have no effect (globe of invulnerability kind).
 */
void EffectBlockSpellsBelow8(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && CastingSpell != 0 && SpellTable[CastingSpell].spell_level < 8)
        CancelIncomingEffect(0);
}

/*
 * AvoidMissile   [$24c12]
 * When the attacker (CurrentPlayer, with a readied weapon) is not next to
 * the creature, the creature dodges the missile with the given chance in
 * 100: no damage, the attack misses and the attacker loses an attack.
 */
void AvoidMissile(struct Player *pl, int16_t chance)
{
    if (CurrentPlayer->readied[0] == NULL)
        return;
    if ((uint8_t)CombatantDistance(CurrentPlayer, pl) <= 1)
        return;
    if (RollDice(1, 100) <= (uint8_t)chance) {
        PlayerMessage(pl, (uint8_t *)MsgAvoidsIt, 10, 1);
        DamageAmount = 0;
        HitRollValue = -1;
        AttacksLeft--;
    }
}

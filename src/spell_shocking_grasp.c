/* spell_shocking_grasp.c - module m40ab4 ($40AB4-$40C3A) of the original program.
 *
 * Shocking grasp (1d8 + 1 per caster level) and sleep (4d4 hit dice of
 * creatures fall asleep).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define STATUS_ANIMATED  1      /* Player.status: animated dead */
#define RACE_MONSTER     6      /* Player.race */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 the spell has several targets */
extern uint8_t SpellWorkA, SpellWorkB;  /* $77B7A/B work bytes of the spells */
#define SleepHitDice   SpellWorkA        /* hit dice the spell can still put to sleep */
#define SleepCost      SpellWorkB        /* hit dice of the target */

extern __far char NoMsgShockingGrasp[]; /* $40AFC "" */
extern __far char MsgFallsAsleep[];     /* $40C2C */

/*
 * SpellShockingGrasp   [$40ab4]
 * Damage type 12.
 */
void SpellShockingGrasp(void)
{
    int16_t damage;

    damage = RollDamageDice(1, 8);
    damage += (uint8_t)SpellCasterLevel(CastingSpell, 0);
    ApplySpellToTargets(CastingSpell, 0, 0, damage, 12, (int32_t)NoMsgShockingGrasp);
}

/*
 * SpellSleep   [$40afe]
 * The targets cost 1, 2, 4, 6 dice for 1..4 hit dice, 10 for a monster of
 * 5 hit dice, 20 otherwise (more than the 16 dice the spell can have: they
 * never sleep).  Animated dead, sleepers and targets that cost more than
 * what is left are skipped.
 */
void SpellSleep(void)
{
    uint8_t i;
    Effect *found;

    AreaSpell = 1;
    SleepHitDice = (uint8_t)RollDice(4, 4);
    for (i = 1; i <= SpellTargetCount; i++) {
        switch (SpellTargets[i]->highest_level) {
        case 1: SleepCost = 1; break;
        case 2: SleepCost = 2; break;
        case 3: SleepCost = 4; break;
        case 4: SleepCost = 6; break;
        case 5:
            if (SpellTargets[i]->race == RACE_MONSTER)
                SleepCost = 10;
            else
                SleepCost = 20;
            break;
        default: SleepCost = 20; break;
        }
        if (SpellTargets[i]->status == STATUS_ANIMATED ||
            FindEffect(SpellTargets[i], EF_ASLEEP, (uint8_t *)&found) ||
            SleepHitDice < SleepCost)
            SpellTargets[i] = NULL;
        else
            SleepHitDice -= SleepCost;
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgFallsAsleep);
}

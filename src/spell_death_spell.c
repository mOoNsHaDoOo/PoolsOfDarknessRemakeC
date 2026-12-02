/* spell_death_spell.c - module m4334C ($4334C-$43482) of the original program.
 *
 * The magic-user spell Death Spell: 2 x 4d20 "hit dice" are shared out
 * among the targets; each one killed costs more the stronger it is.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DAMAGE_DEATH       0x40     /* DamageType of a magical death */
#define CF2_DEATH_IMMUNE   0x08     /* Player.creature_flags2: cannot be slain */
#define COST_UNKILLABLE    0xa2     /* more than the pool can ever hold */

extern uint8_t  AreaSpell;                 /* $76C54 the spell hits an area */
extern uint16_t  DamageType;                /* kind of the damage being dealt */
extern int16_t   DamageAmount;              /* damage being dealt (events may cancel it) */
extern uint8_t  SpellTargetCount;          /* $76C52 */
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */
extern uint8_t  SpellWorkA, SpellWorkB;
#define DeathPool  SpellWorkA             /* $77B7A hit dice the spell can still slay */
#define DeathCost  SpellWorkB             /* $77B7B cost of the current target */

extern __far char MsgDropsDead[];        /* $43476 */

/* what slaying a creature costs, by its hit dice */
static void set_death_cost(struct Player *target)
{
    switch (target->highest_level) {
    case 0:  DeathCost = 1; break;
    case 1:  DeathCost = 2; break;
    case 3:  DeathCost = 8; break;
    case 5:  DeathCost = 0x10; break;
    case 6:  DeathCost = (target->hp_max <= 0x33) ? 0x10 : 0x14; break;
    case 8:  DeathCost = 0x14; break;
    default: DeathCost = COST_UNKILLABLE; break;
    }
}

/*
 * SpellDeathSpell   [$4334c]
 * Targets that survive are taken off the target list.
 */
void SpellDeathSpell(void)
{
    struct Player *target;
    uint8_t i;

    AreaSpell = 1;
    DamageType = DAMAGE_DEATH;
    DeathPool = (uint8_t)(RollDice(4, 20) * 2);
    for (i = 1; i <= SpellTargetCount; i++) {
        target = SpellTargets[i];
        set_death_cost(target);
        DamageAmount = 100;
        TriggerEvent(9, (uint8_t *)&target);      /* may cancel the damage */
        if (!(target->creature_flags2 & CF2_DEATH_IMMUNE) && DeathPool >= DeathCost &&
            DamageAmount != 0) {
            DeathPool -= DeathCost;
            KnockOut(target, STATUS_DEAD, (int32_t)MsgDropsDead);
        } else {
            SpellTargets[i] = NULL;
        }
    }
}

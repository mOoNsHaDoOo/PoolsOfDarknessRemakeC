/* spell_fireball.c - module m419a4 ($419A4-$41BB0) of the original
 * program.
 *
 * Fireball, and haste (which also cancels slow, as slow cancels haste).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char NoMsgFireball[];      /* $41AA8 "" */
extern __far char MsgIsHasted[];        /* $41BA6 */

/*
 * SpellFireball   [$419a4]
 * One d6 per caster level (damage type 9, DMG_FIRE | DMG_MAGIC) on
 * everyone in the area around the cell aimed at; the necklace of
 * missiles rolls 2 x 1d3 + 1 dice instead, the delayed blast fireball
 * adds one point per die.  Outside the dungeon areas the targets are all
 * the combatants found within 2 cells of that cell.
 */
void SpellFireball(void)
{
    uint8_t dice, extra;
    uint8_t i;

    AreaSpell = 1;
    if (CastingSpell == SP_NECKLACE_OF_MISSILES)
        dice = (uint8_t)(RollDice(1, 3) * 2 + 1);
    else
        dice = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    if (GameVars->dungeon_area == 0) {
        FindInArea(TargetX, TargetY, 2, 0xff, 1);
        for (i = 1; i <= AreaCount; i++)
            SpellTargets[i] = COMBATANT(AreaFound[i - 1].combatant);
        SpellTargetCount = AreaCount;
    }
    CenterView(TargetX, TargetY, 0, 8);
    extra = (CastingSpell == SP_DELAYED_BLAST_FIREBALL) ? dice : 0;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(dice, 6) + extra, 9,
                        NoMsgFireball);
}

/*
 * CounterEffectOnSide   [$41aaa]
 * Keeps the targets of the given side, as many as the caster level; on a
 * target that has 'effect' (the opposite spell) it is only cancelled.
 * The others get the spell, and their attacks of the round are counted
 * again (EVENT_ROUND_ATTACKS).
 */
void CounterEffectOnSide(int16_t effect, int16_t side, char *message)
{
    uint8_t left;
    uint8_t i;

    AreaSpell = 1;
    left = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i]->combat_side == (uint8_t)side && left != 0) {
            left--;
            if (CureEffect(SpellTargets[i], (uint8_t)effect))
                SpellTargets[i] = NULL;
        } else {
            SpellTargets[i] = NULL;
        }
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, message);
    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i] != NULL)
            TriggerEvent(EVENT_ROUND_ATTACKS, &SpellTargets[i]);
    }
}

/*
 * SpellHaste   [$41b8a]
 * The caster's side; cancels slow.
 */
void SpellHaste(void)
{
    CounterEffectOnSide(EF_SLOWED, (int8_t)CurrentPlayer->combat_side, MsgIsHasted);
}

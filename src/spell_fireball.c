/* spell_fireball.c - module m419a4 ($419A4-$41BB0) of the original
 * program.
 *
 * Fireball, and haste (which also cancels slow, as slow cancels haste).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_FIREBALL_ITEM  0x85   /* fireball of an item: (1d3 * 2 + 1)d6 */
#define SPELL_FIREBALL_73    0x73   /* the fireball that adds its dice to the damage */
#define EVENT_SPELL_EFFECT   0x12   /* TriggerEvent: a spell effect was added */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 */
extern struct CombatantSlots Combatants; /* $75E2A */
extern uint8_t AreaCount;               /* $76D44 combatants found by FindInArea */
extern int8_t TargetX, TargetY;         /* $76C50/1 cell aimed at */
extern struct AreaHit AreaFound[];    /* $76C54 combatants found by FindInArea */

extern __far char NoMsgFireball[];      /* $41AA8 "" */
extern __far char MsgIsHasted[];        /* $41BA6 */

/*
 * SpellFireball   [$419a4]
 * One d6 per caster level (fire, damage type 9) on everyone in the area
 * around the cell aimed at.  Outside the dungeon areas the targets are
 * all the combatants found around that cell.
 */
void SpellFireball(void)
{
    uint8_t dice, extra;
    uint8_t i;

    AreaSpell = 1;
    if (CastingSpell == SPELL_FIREBALL_ITEM)
        dice = (uint8_t)(RollDice(1, 3) * 2 + 1);
    else
        dice = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    if (GameVars->dungeon_area == 0) {
        FindInArea(TargetX, TargetY, 2, 0xff, 1);
        for (i = 1; i <= AreaCount; i++)
            SpellTargets[i] = Combatants.number[AreaFound[i - 1].combatant - 1];
        SpellTargetCount = AreaCount;
    }
    CenterView(TargetX, TargetY, 0, 8);
    extra = (CastingSpell == SPELL_FIREBALL_73) ? dice : 0;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(dice, 6) + extra, 9,
                        (int32_t)NoMsgFireball);
}

/*
 * CounterEffectOnSide   [$41aaa]
 * Keeps the targets of the given side, as many as the caster level; on a
 * target that has 'effect' (the opposite spell) it is only cancelled.
 * The others get the spell, and the event of a new effect.
 */
void CounterEffectOnSide(int16_t effect, int16_t side, int32_t message)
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
            TriggerEvent(EVENT_SPELL_EFFECT, (uint8_t *)&SpellTargets[i]);
    }
}

/*
 * SpellHaste   [$41b8a]
 * The caster's side; cancels slow.
 */
void SpellHaste(void)
{
    CounterEffectOnSide(EF_SLOWED, (int8_t)CurrentPlayer->combat_side, (int32_t)MsgIsHasted);
}

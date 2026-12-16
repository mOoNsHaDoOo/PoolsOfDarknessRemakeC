/* spell_irresistible_dance.c - module m43B38 ($43B38-$43C02) of the original program.
 *
 * The magic-user spell Otto's Irresistible Dance: a touch spell (attack
 * roll against the target's armour class); the dancer is befuddled.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgBeginsToDance[];    /* $43BEA */

/* adds one of the two effects of the dance for the spell's duration */
static void add_dance_effect(struct Player *target, uint16_t type, char *text)
{
    uint8_t level = (uint8_t)SpellCasterLevel(SP_IRRESISTIBLE_DANCE, 1);
    int16_t duration = SpellDuration(SP_IRRESISTIBLE_DANCE);

    ApplySpellEffect(target, type, duration, level, 0, 0, 0, text);
}

/*
 * SpellIrresistibleDance   [$43b38]
 * The caster needs an attack roll against the target's armour class
 * (recomputed, then EVENT_ARMOR_CLASS may change it); on a hit the
 * target gets the befuddled effect (silently) and the dancing effect.
 */
void SpellIrresistibleDance(void)
{
    struct Player *target = FirstSpellTarget;

    RecalcStats(target);
    TriggerEvent(EVENT_ARMOR_CLASS, &target);
    if (AttackRoll(CurrentPlayer, target, target->armor_class)) {
        add_dance_effect(target, EF_BEFUDDLED, EmptyTextPtr);
        add_dance_effect(target, EF_DANCING, MsgBeginsToDance);
    }
}

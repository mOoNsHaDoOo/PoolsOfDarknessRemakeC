/* spell_irresistible_dance.c - module m43B38 ($43B38-$43C02) of the original program.
 *
 * The magic-user spell Otto's Irresistible Dance: a touch spell (attack
 * roll against the target's armour class); the dancer is befuddled.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_IRRESISTIBLE_DANCE  0x79
#define EF_DANCING                0x76    /* effect type $76: dancing wildly */

extern __far char MsgBeginsToDance[];    /* $43BEA */

/* AttackRoll(attacker, defender, armour class): the generated prototype
 * splits the defender pointer into two words */
#define ATTACK_ROLL(att, def, ac) \
    AttackRoll((att), (int16_t)((uint32_t)(def) >> 16), (int16_t)(uint32_t)(def), (ac))

/* adds one of the two effects of the dance for the spell's duration */
static void add_dance_effect(struct Player *target, uint16_t type, uint8_t *text)
{
    uint8_t level = (uint8_t)SpellCasterLevel(SPELL_IRRESISTIBLE_DANCE, 1);
    int16_t duration = SpellDuration(SPELL_IRRESISTIBLE_DANCE);

    ApplySpellEffect(target, type, duration, level, 0, 0, 0, text);
}

/*
 * SpellIrresistibleDance   [$43b38]
 * Event 11 (touched by a spell) may change the target.
 */
void SpellIrresistibleDance(void)
{
    struct Player *target = FirstSpellTarget;

    RecalcStats(target);
    TriggerEvent(11, (uint8_t *)&target);
    if (ATTACK_ROLL(CurrentPlayer, target, target->armor_class)) {
        add_dance_effect(target, EF_BEFUDDLED, (uint8_t *)EmptyTextPtr);
        add_dance_effect(target, EF_DANCING, (uint8_t *)MsgBeginsToDance);
    }
}

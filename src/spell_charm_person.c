/* spell_charm_person.c - module m406f0 ($406F0-$407FA) of the original program.
 *
 * Burning hands (1 hit point of damage per caster level) and charm person.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char NoMsgBurningHands[];  /* $40724 "" */
extern __far char MsgCharmUnaffected[]; /* $407E0 */
extern __far char MsgIsCharmed[];       /* $407EE */

/*
 * SpellBurningHands   [$406f0]
 * Burning hands: 1 point of damage per caster level (uncapped) to the
 * targets, DamageType DMG_FIRE | DMG_MAGIC.
 */
void SpellBurningHands(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, (uint8_t)SpellCasterLevel(CastingSpell, 0),
                        DMG_FIRE | DMG_MAGIC, NoMsgBurningHands);
}

/*
 * SpellCharmPerson   [$40726]
 * Only a person can be charmed: not a monster without creature flags,
 * nothing larger than man size.  The parameter of the charm effect is the
 * caster's side * $80 + his level; the charm handler is called at once.
 */
void SpellCharmPerson(void)
{
    uint8_t level;
    Player *target = FirstSpellTarget;
    Effect *charm;

    if (target == NULL)
        return;
    if ((target->race == RACE_MONSTER && target->creature_flags == 0) ||
        target->combat_size > 1) {
        PlayerMessage(target, MsgCharmUnaffected, PANEL_MESSAGE_ROW, 1);
        return;
    }
    /* the caster level first, then the side (the original order) */
    level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
    ApplySpellToTargets(CastingSpell, ((int8_t)CurrentPlayer->combat_side << 7) + level,
                        1, 0, 0, MsgIsCharmed);
    if (FindEffect(target, EF_CHARMED, &charm))
        CallEffectHandler(EF_CHARMED, target, charm, 0);
}

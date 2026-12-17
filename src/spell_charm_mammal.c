/* spell_charm_mammal.c - module m42c7c ($42C7C-$42EE8) of the original program.
 *
 * Cone of cold, feeblemind, scroll of protection, charm person or
 * mammal.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char NoMsgConeOfCold[];    /* $42D30 "" */
extern __far char NoMsgFeeblemind[];    /* $42DEE "" */
extern __far char NoMsgScrollProtection[]; /* $42E0E "" */
extern __far char FmtMammalIsEffect[];  /* $42ED8 verb and %s: the name of the effect */
extern __far char FmtMammalIsNotEffect[];/* $42EDE negated verb and %s: the name of the effect */

/*
 * SpellConeOfCold   [$42c7c]
 * A cone (level + 1) / 2 cells long from the caster towards the cell
 * aimed at; one d4 + 1 per caster level, damage DMG_COLD | DMG_MAGIC.
 */
void SpellConeOfCold(void)
{
    Player *caster = CurrentPlayer;
    uint8_t level, length;
    int8_t x, y;

    AreaSpell = 1;
    level = (uint8_t)SpellCasterLevel(CastingSpell, 0);
    length = (uint8_t)(((uint8_t)SpellCasterLevel(CastingSpell, 0) + 1) / 2);
    if (length < 1)
        length = 1;
    y = CombatantY(caster);
    x = CombatantX(caster);
    FindConeTargets(x, y, TargetX, TargetY, 2, length);
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(level, 4) + level, DMG_COLD | DMG_MAGIC,
                        NoMsgConeOfCold);
}

/*
 * SpellFeeblemind   [$42d32]
 * The saving throw is harder for magic-users (+4) and other classes (+2),
 * easier for clerics, while the spell is cast.  A feebleminded character
 * forgets the spells he was about to memorize.
 */
void SpellFeeblemind(void)
{
    Player *target = FirstSpellTarget;
    uint8_t old_save_vs_spell;
    Effect *found;
    uint8_t i;

    old_save_vs_spell = target->saving_throw[SAVE_VS_SPELL];
    switch ((int8_t)target->char_class) {
    case CC_CLERIC:     target->saving_throw[SAVE_VS_SPELL]--;    break;
    case CC_MAGE:       target->saving_throw[SAVE_VS_SPELL] += 4; break;
    default:               target->saving_throw[SAVE_VS_SPELL] += 2; break;
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, NoMsgFeeblemind);
    if (FindEffect(target, EF_MENTALLY_ENFEEBLED, &found)) {
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            if (target->memorized[i] & SPELL_SELECTED)
                target->memorized[i] = 0;
        }
        CallEffectHandler(EF_MENTALLY_ENFEEBLED, target, NULL, 0);
    }
    target->saving_throw[SAVE_VS_SPELL] = old_save_vs_spell;
}

/*
 * ScrollOfProtection   [$42df0]
 * Scroll of protection: the targets get the spell's effect (no message).
 */
void ScrollOfProtection(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, NoMsgScrollProtection);
}

/*
 * SpellCharmPersonOrMammal   [$42e10]
 * A person (race below monster) or a mammal can be charmed: as charm
 * person, the parameter is the caster's side * $80 + his level.
 */
void SpellCharmPersonOrMammal(void)
{
    uint8_t level;
    Player *target = FirstSpellTarget;
    Effect *charm;
    char *message;

    if (target == NULL)
        return;
    if ((int8_t)target->race < RACE_MONSTER || (target->creature_flags & CREATURE_MAMMAL)) {
        message = FormatText(FmtMammalIsEffect, EffectNames[EF_CHARMED]);
        /* the caster level first, then the side (the original order) */
        level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
        ApplySpellToTargets(CastingSpell, ((int8_t)CurrentPlayer->combat_side << 7) + level,
                            1, 0, 0, message);
        if (FindEffect(target, EF_CHARMED, &charm))
            CallEffectHandler(EF_CHARMED, target, charm, 0);
    } else {
        PlayerMessage(target,
                      FormatText(FmtMammalIsNotEffect, EffectNames[EF_CHARMED]),
                      PANEL_MESSAGE_ROW, 1);
    }
}

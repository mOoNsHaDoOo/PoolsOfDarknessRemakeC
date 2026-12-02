/* spell_charm_mammal.c - module m42c7c ($42C7C-$42EE8) of the original program.
 *
 * Cone of cold, feeblemind, scroll of protection, charm person or
 * mammal.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define RACE_MONSTER     6      /* Player.race: below are the races of persons */
#define CREATURE_MAMMAL  0x02   /* Player.creature_flags */
#define SAVE_VS_SPELL    4      /* index of Player.saving_throw */
#define CLASS_CLERIC     0      /* Player.char_class */
#define CLASS_MAGIC_USER 5
#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* selected, not memorized yet */

extern uint8_t AreaSpell;               /* $76C53 */
extern int8_t TargetX, TargetY;         /* $76C50/1 cell aimed at */
extern __far char NoMsgConeOfCold[];    /* $42D30 "" */
extern __far char NoMsgFeeblemind[];    /* $42DEE "" */
extern __far char NoMsgScrollProtection[]; /* $42E0E "" */
extern __far char FmtMammalIsEffect[];  /* $42ED8 "is %s" */
extern __far char FmtMammalIsNotEffect[];/* $42EDE "is not %s" */

/*
 * SpellConeOfCold   [$42c7c]
 * A cone (level + 1) / 2 cells long from the caster towards the cell
 * aimed at; one d4 + 1 per caster level, damage type 10.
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
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(level, 4) + level, 10,
                        (int32_t)NoMsgConeOfCold);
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
    uint8_t saved_throw;
    Effect *found;
    uint8_t i;

    saved_throw = target->saving_throw[SAVE_VS_SPELL];
    switch ((int8_t)target->char_class) {
    case CLASS_CLERIC:     target->saving_throw[SAVE_VS_SPELL]--;    break;
    case CLASS_MAGIC_USER: target->saving_throw[SAVE_VS_SPELL] += 4; break;
    default:               target->saving_throw[SAVE_VS_SPELL] += 2; break;
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)NoMsgFeeblemind);
    if (FindEffect(target, EF_MENTALLY_ENFEEBLED, (uint8_t *)&found)) {
        for (i = 0; i < MEMORIZED_SIZE; i++) {
            if (target->memorized[i] & SPELL_SELECTED)
                target->memorized[i] = 0;
        }
        CallEffectHandler(EF_MENTALLY_ENFEEBLED, target, NULL, 0);
    }
    target->saving_throw[SAVE_VS_SPELL] = saved_throw;
}

/*
 * ScrollOfProtection   [$42df0]
 */
void ScrollOfProtection(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)NoMsgScrollProtection);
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
    int32_t message;

    if (target == NULL)
        return;
    if ((int8_t)target->race < RACE_MONSTER || (target->creature_flags & CREATURE_MAMMAL)) {
        message = FormatText((int32_t)FmtMammalIsEffect, (int32_t)EffectNames[EF_CHARMED]);
        /* the caster level first, then the side (the original order) */
        level = (uint8_t)SpellCasterLevel(CastingSpell, 1);
        ApplySpellToTargets(CastingSpell, ((int8_t)CurrentPlayer->combat_side << 7) + level,
                            1, 0, 0, message);
        if (FindEffect(target, EF_CHARMED, (uint8_t *)&charm))
            CallEffectHandler(EF_CHARMED, target, (Player *)charm, 0);
    } else {
        PlayerMessage(target,
                      (uint8_t *)FormatText((int32_t)FmtMammalIsNotEffect, (int32_t)EffectNames[EF_CHARMED]),
                      10, 1);
    }
}

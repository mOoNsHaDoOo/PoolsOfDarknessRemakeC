/* spell_mass_charm.c - module m439DA ($439DA-$43B38) of the original program.
 *
 * The magic-user spell Mass Charm: charms enemies whose levels (hit dice)
 * add up to at most twice the caster's level.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define CF2_CHARMABLE    0x02     /* Player.creature_flags2: can be charmed */
#define SAVE_VS_SPELL    4

extern uint8_t AreaSpell;
extern uint8_t SpellTargetCount;
extern struct Player *SpellTargets[];    /* targets 1..SpellTargetCount */

extern __far char MsgCharmUnaffected2[];  /* $43B1E */
extern __far char MsgIsCharmed2[];        /* $43B2C */

/*
 * SpellMassCharm   [$439da]
 * Targets are taken in order; one too strong for the levels left is
 * skipped, and the spell stops when the levels are used up exactly.
 * Large creatures, those that cannot be charmed and members of the
 * caster's side are unaffected.  The charm (parameter: caster level, plus
 * $80 for a caster of side 1) is started at once by its effect handler.
 */
void SpellMassCharm(void)
{
    struct Player *target;
    struct Effect *charm;
    uint8_t i;
    uint8_t levels_used = 0;
    uint8_t levels_max;
    uint8_t hit_dice;
    int8_t used_up = 0;
    int8_t saved;
    uint16_t param;
    int16_t duration;

    AreaSpell = 1;
    levels_max = (uint8_t)(SpellCasterLevel(CastingSpell, 0) * 2);
    for (i = 1; i <= SpellTargetCount && !used_up; i++) {
        target = SpellTargets[i];
        if (target == NULL)
            continue;
        if (!(target->creature_flags2 & CF2_CHARMABLE) || target->combat_size > 1 ||
            target->combat_side == CurrentPlayer->combat_side) {
            PlayerMessage(target, (uint8_t *)MsgCharmUnaffected2, 10, 1);
            continue;
        }
        hit_dice = target->highest_level;
        if (hit_dice + levels_used > levels_max)
            continue;
        levels_used += hit_dice;
        used_up = (levels_used == levels_max);

        saved = SavingThrow(target, SAVE_VS_SPELL, -2);
        param = (uint8_t)SpellCasterLevel(CastingSpell, 1);
        param += (int16_t)(int8_t)CurrentPlayer->combat_side << 7;
        duration = SpellDuration(CastingSpell);
        ApplySpellEffect(target, EF_CHARMED, duration, param, 1, 1, saved,
                         (uint8_t *)MsgIsCharmed2);
        if (FindEffect(target, EF_CHARMED, (uint8_t *)&charm))
            CallEffectHandler(EF_CHARMED, target, (struct Player *)charm, 0);  /* (effect) */
    }
}

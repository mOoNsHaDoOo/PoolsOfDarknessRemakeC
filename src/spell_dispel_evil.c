/* spell_dispel_evil.c - module m42410 ($42410-$424C8) of the original program.
 *
 * Cure critical wounds (3d8+3), cause critical wounds (3d8+3), dispel
 * evil.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char NoMsgCauseCritical[]; /* $42476 "" */
extern __far char NoMsgDispelEvil[];    /* $424BA "" */
extern __far char MsgDispelEvilAffected[]; /* $424BB */

/*
 * SpellCureCriticalWounds   [$42410]
 * Heals the first target 3d8 + 3 hit points and tells it.
 */
void SpellCureCriticalWounds(void)
{
    if (SpellTargetCount != 0 && HealPlayer(FirstSpellTarget, RollDice(3, 8) + 3, 0))
        ReportHealing(FirstSpellTarget);
}

/*
 * SpellCauseCriticalWounds   [$42446]
 * 3d8 + 3 damage, damage type 8 (DMG_MAGIC).
 */
void SpellCauseCriticalWounds(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(3, 8) + 3, 8, NoMsgCauseCritical);
}

/*
 * SpellDispelEvil   [$42478]
 * The caster gets the dispelling evil effect, then the spell works on the
 * targets.
 */
void SpellDispelEvil(void)
{
    ApplySpellEffect(CurrentPlayer, EF_DISPELLING_EVIL, SpellDuration(SP_DISPEL_EVIL),
                     0, 0, 0, 0, NoMsgDispelEvil);
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgDispelEvilAffected);
}

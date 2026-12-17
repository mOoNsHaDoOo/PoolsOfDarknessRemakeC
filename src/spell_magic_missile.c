/* spell_magic_missile.c - module m40a2c ($40A2C-$40AB4) of the original program.
 *
 * Magic missile: one missile of 1d4+1 for every two caster levels (from
 * level 1); shield.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char NoMsgMagicMissile[];  /* $40A88 "" */
extern __far char MsgIsShielded[];      /* $40AA8 */

/*
 * SpellMagicMissile   [$40a2c]
 * (level + 1) / 2 missiles: that many d4, plus one per missile; damage
 * type 8.
 */
void SpellMagicMissile(void)
{
    uint8_t level_plus_one;   /* caster level + 1: twice the missiles, rounded up */
    int16_t damage;

    level_plus_one = (uint8_t)SpellCasterLevel(CastingSpell, 0) + 1;
    damage = RollDamageDice(level_plus_one / 2, 4);
    ApplySpellToTargets(CastingSpell, 0, 0, damage + level_plus_one / 2, 8, NoMsgMagicMissile);
}

/*
 * SpellShield   [$40a8a]
 * Gives the shield effect to the targets.
 */
void SpellShield(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsShielded);
}

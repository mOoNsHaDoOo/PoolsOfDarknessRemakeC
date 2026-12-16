/* spell_ice_storm.c - module m42bee ($42BEE-$42C50) of the original program.
 *
 * Ice storm (3d10) and minor globe of invulnerability.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char NoMsgIceStorm[];      /* $42C22 "" */
extern __far char MsgGlobeProtected[];  /* $42C42 */

/*
 * SpellIceStorm   [$42bee]
 * 3d10 damage of type 8 (DMG_MAGIC alone: not DMG_COLD).
 */
void SpellIceStorm(void)
{
    AreaSpell = 1;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(3, 10), 8, NoMsgIceStorm);
}

/*
 * SpellMinorGlobe   [$42c24]
 * Minor globe of invulnerability: the targets get the spell's effect.
 */
void SpellMinorGlobe(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgGlobeProtected);
}

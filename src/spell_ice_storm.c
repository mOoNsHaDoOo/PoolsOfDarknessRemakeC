/* spell_ice_storm.c - module m42bee ($42BEE-$42C50) of the original program.
 *
 * Ice storm (3d10) and minor globe of invulnerability.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t AreaSpell;               /* $76C53 */

extern __far char NoMsgIceStorm[];      /* $42C22 "" */
extern __far char MsgGlobeProtected[];  /* $42C42 */

/*
 * SpellIceStorm   [$42bee]
 * Damage type 8.
 */
void SpellIceStorm(void)
{
    AreaSpell = 1;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(3, 10), 8, (int32_t)NoMsgIceStorm);
}

/*
 * SpellMinorGlobe   [$42c24]
 */
void SpellMinorGlobe(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgGlobeProtected);
}

/* spell_protection.c - module m40694 ($40694-$406C0) of the original program.
 *
 * Protection from evil / good: the effect of the spell table.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsProtected[];     /* $406B2 */

/*
 * SpellProtection   [$40694]
 */
void SpellProtection(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgIsProtected);
}

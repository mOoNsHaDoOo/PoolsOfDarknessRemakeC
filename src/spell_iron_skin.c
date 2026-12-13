/* spell_iron_skin.c - module m439AE ($439AE-$439DA) of the original program.
 *
 * The spell Iron Skin.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIronSkinProtected[]; /* $439CC */

/*
 * SpellIronSkin   [$439ae]
 * Iron skin: the spell's effect on its targets.
 */
void SpellIronSkin(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIronSkinProtected);
}

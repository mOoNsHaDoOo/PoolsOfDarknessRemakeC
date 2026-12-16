/* wand_of_paralyzation.c - module m420ae ($420AE-$420F8) of the original program.
 *
 * Javelin of lightning (a bolt of 20 points, 3 cells long, that does not
 * bounce) and wand of paralyzation.  The module ends with the first bytes
 * of PotionOfHealing (LAB_420F2, its real entry, kept in assembler).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsParalyzed[];     /* $420E4 */

/*
 * JavelinOfLightning   [$420ae]
 * Javelin of lightning: a bolt 3 long of 20 points that does not bounce;
 * DamageType is DMG_ELECTRICITY | DMG_MAGIC ($0C, one constant in the
 * original).
 */
void JavelinOfLightning(void)
{
    DamageType = DMG_ELECTRICITY | DMG_MAGIC;
    LightningBoltPath(3, 20, 0);
}

/*
 * WandOfParalyzation   [$420c6]
 * Wand of paralyzation: the spell's effect on its targets.
 */
void WandOfParalyzation(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsParalyzed);
}

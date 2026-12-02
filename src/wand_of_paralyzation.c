/* wand_of_paralyzation.c - module m420ae ($420AE-$420F8) of the original program.
 *
 * Javelin of lightning (a bolt of 20 points, 3 cells long, that does not
 * bounce) and wand of paralyzation.  The module ends with the first bytes
 * of PotionOfHealing (LAB_420F2, its real entry, kept in assembler).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t DamageType;              /* $76AD2 */

extern __far char MsgIsParalyzed[];     /* $420E4 */

/*
 * JavelinOfLightning   [$420ae]
 */
void JavelinOfLightning(void)
{
    DamageType = 12;
    LightningBoltPath(3, 20, 0);
}

/*
 * WandOfParalyzation   [$420c6]
 */
void WandOfParalyzation(void)
{
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, (int32_t)MsgIsParalyzed);
}

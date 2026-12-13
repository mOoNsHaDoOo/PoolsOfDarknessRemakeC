/* potion_of_speed.c - module m41fba ($41FBA-$41FF4) of the original program.
 *
 * Potion of speed: cancels slow, otherwise hastes.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsSpeedy[];        /* $41FEA */

/*
 * PotionOfSpeed   [$41fba]
 * Cures slowness if the drinker is slowed, otherwise hastes him.
 */
void PotionOfSpeed(void)
{
    if (!CureEffect(FirstSpellTarget, EF_SLOWED))
        ApplySpellToTargets(CastingSpell, 0, 0, 0, 0, MsgIsSpeedy);
}

/* spell_mirror_image.c - module m40eae ($40EAE-$40F08) of the original program.
 *
 * Mirror image: the parameter of the effect holds the number of images
 * (1d4, bits 5-7) and the caster level (bits 0-4).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsDuplicated[];    /* $40EFA */

/*
 * SpellMirrorImage   [$40eae]
 * Mirror image: the effect's parameter holds the number of images (1d4,
 * bits 5-7) and the caster level (bits 0-4).
 */
void SpellMirrorImage(void)
{
    uint8_t param;

    param = (uint8_t)(RollDice(1, 4) << 5);
    param |= (uint8_t)SpellCasterLevel(CastingSpell, 1);
    ApplySpellToTargets(CastingSpell, param, 0, 0, 0, MsgIsDuplicated);
}

/* spell_cause_disease.c - module m414f0 ($414F0-$41552) of the original program.
 *
 * Cause disease: the disease effect, whose handler is called at once.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtDiseaseIsEffect[]; /* $4154C "is %s" */

/*
 * SpellCauseDisease   [$414f0]
 */
void SpellCauseDisease(void)
{
    Effect *disease;

    ApplySpellToTargets(CastingSpell, 0, 1, 0, 0,
                        FormatText((int32_t)FmtDiseaseIsEffect, (int32_t)EffectNames[EF_DISEASED]));
    if (FindEffect(FirstSpellTarget, EF_DISEASED, (uint8_t *)&disease))
        CallEffectHandler(EF_DISEASED, FirstSpellTarget, (Player *)disease, 0);
}

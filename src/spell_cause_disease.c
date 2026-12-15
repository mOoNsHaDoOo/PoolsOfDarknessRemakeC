/* spell_cause_disease.c - module m414f0 ($414F0-$41552) of the original program.
 *
 * Cause disease: the disease effect, whose handler is called at once.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char FmtDiseaseIsEffect[]; /* $4154C verb and %s: the name of the effect */

/*
 * SpellCauseDisease   [$414f0]
 * Cause disease: the disease effect on the target, then its handler is
 * called at once if the target got it.
 */
void SpellCauseDisease(void)
{
    Effect *disease;

    ApplySpellToTargets(CastingSpell, 0, 1, 0, 0,
                        FormatText(FmtDiseaseIsEffect, EffectNames[EF_DISEASED]));
    if (FindEffect(FirstSpellTarget, EF_DISEASED, &disease))
        CallEffectHandler(EF_DISEASED, FirstSpellTarget, disease, 0);
}

/* spell_cure_disease.c - module m414c6 ($414C6-$414F0) of the original program.
 *
 * Cure disease.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgDiseaseCured[];    /* $414E6 */

/*
 * SpellCureDisease   [$414c6]
 * Removes the diseases of the first target and tells it (always:
 * CureDiseaseEffects returns 1).
 */
void SpellCureDisease(void)
{
    if (CureDiseaseEffects())
        PlayerMessage(FirstSpellTarget, MsgDiseaseCured, PANEL_MESSAGE_ROW, 0);
}

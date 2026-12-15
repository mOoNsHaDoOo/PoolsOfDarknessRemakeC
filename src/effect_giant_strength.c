/* effect_giant_strength.c - module m26432 ($26432-$2646A) of the original program.
 *
 * Effect handler (see snakes_effect.c) of the giant strength potion.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern char *TextGains;  /* $73282 points to the verb of the strength gain (ends with a space) */
extern __far char FmtGainsStrength[];   /* $26464 "%s%s" */

/*
 * EffectGiantStrength   [$26432]
 * Only says that the creature gains giant strength.
 */
void EffectGiantStrength(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        PlayerMessage(pl, FormatText(FmtGainsStrength, TextGains,
                                              EffectNames[EF_GIANT_STRENGTH]),
                      PANEL_MESSAGE_ROW, 1);
}

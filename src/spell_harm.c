/* spell_harm.c - module m41f36 ($41F36-$41FBA) of the original program.
 *
 * Harm: the target is diseased and left with 1d4 hit points.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char NoMsgHarm[];          /* $41FB2 "" */
extern __far char FmtHarmIsEffect[];    /* $41FB3 verb + effect name (%s) */

/*
 * SpellHarm   [$41f36]
 * Damage type 8.  A target with 4 hit points or less loses none.
 */
void SpellHarm(void)
{
    Player *target = FirstSpellTarget;

    DamageType = DMG_MAGIC;
    ApplySpellEffect(target, EF_DISEASED, 0, 0, 0, 0, 0, NoMsgHarm);
    PlayerMessage(target, FormatText(FmtHarmIsEffect, EffectNames[EF_DISEASED]),
                  PANEL_MESSAGE_ROW, 1);
    if (target->hp > 4)
        DamagePlayer(target, target->hp - RollDice(1, 4), 0, 0);
}

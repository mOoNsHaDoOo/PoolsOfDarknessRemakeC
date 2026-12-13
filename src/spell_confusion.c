/* spell_confusion.c - module m42798 ($42798-$42838) of the original program.
 *
 * Confusion: at most 2d8 targets are confused, unless they save.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsConfused2[];      /* $4282C */

/*
 * SpellConfusion   [$42798]
 * Confusion: at most 2d8 of the targets, each confused unless it saves
 * against spells.
 */
void SpellConfusion(void)
{
    uint8_t i, most;
    Player *target;
    int8_t saved;

    AreaSpell = 1;
    most = (uint8_t)RollDice(2, 8);
    if (SpellTargetCount > most)
        SpellTargetCount = most;
    for (i = 1; i <= SpellTargetCount; i++) {
        if (SpellTargets[i] == NULL)
            continue;
        target = SpellTargets[i];
        saved = SavingThrow(target, SAVE_VS_SPELL, 0);
        ApplySpellEffect(target, EF_CONFUSED, SpellDuration(SP_CONFUSION), 0, 0, 1, saved,
                         MsgIsConfused2);
    }
    AreaSpell = 0;
}

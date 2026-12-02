/* spell_confusion.c - module m42798 ($42798-$42838) of the original program.
 *
 * Confusion: at most 2d8 targets are confused, unless they save.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_CONFUSION  0x52
#define SAVE_VS_SPELL    4      /* index of Player.saving_throw */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 */

extern __far char MsgIsConfused2[];      /* $4282C */

/*
 * SpellConfusion   [$42798]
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
        ApplySpellEffect(target, EF_CONFUSED, SpellDuration(SPELL_CONFUSION), 0, 0, 1, saved,
                         (uint8_t *)MsgIsConfused2);
    }
    AreaSpell = 0;
}

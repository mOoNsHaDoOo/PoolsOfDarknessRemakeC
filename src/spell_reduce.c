/* spell_reduce.c - module m40964 ($40964-$409E6) of the original program.
 *
 * Reduce: undoes enlarge, unless the target saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SAVE_VS_SPELL  4        /* index of Player.saving_throw */

extern uint8_t SpellTargetCount;        /* $76C52 */

extern __far char MsgHasBeenReduced[];  /* $409D4 */

/*
 * SpellReduce   [$40964]
 */
void SpellReduce(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    if (target == NULL || SpellTargetCount == 0)
        return;
    if (SavingThrow(target, SAVE_VS_SPELL, 0))
        return;
    if (FindEffect(target, EF_ENLARGED, (uint8_t *)&found)) {
        RemoveEffect(target, EF_ENLARGED, NULL);
        RecomputeStat(target, AB_STR);
        PlayerMessage(target, (uint8_t *)MsgHasBeenReduced, 10, 1);
    }
}

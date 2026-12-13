/* spell_reduce.c - module m40964 ($40964-$409E6) of the original program.
 *
 * Reduce: undoes enlarge, unless the target saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgHasBeenReduced[];  /* $409D4 */

/*
 * SpellReduce   [$40964]
 * Undoes an enlarge on the first target unless he saves: the effect is
 * removed and his strength recomputed; a target not enlarged is not
 * affected.
 */
void SpellReduce(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    if (target == NULL || SpellTargetCount == 0)
        return;
    if (SavingThrow(target, SAVE_VS_SPELL, 0))
        return;
    if (FindEffect(target, EF_ENLARGED, &found)) {
        RemoveEffect(target, EF_ENLARGED, NULL);
        RecomputeStat(target, AB_STR);
        PlayerMessage(target, MsgHasBeenReduced, PANEL_MESSAGE_ROW, 1);
    }
}

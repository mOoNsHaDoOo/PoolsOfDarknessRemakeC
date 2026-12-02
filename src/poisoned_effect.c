/* poisoned_effect.c - module m243fc ($243FC-$2446A) of the original program.
 *
 * Effect handler of poison (see snakes_effect.c for the handlers).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char MsgDiesFromPoison[];   /* $24458 */

/*
 * PoisonedEffect   [$243fc]
 * A creature still poisoned dies; the slow poison that kept it alive is
 * removed quietly.
 */
void PoisonedEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Effect *found;

    if ((uint8_t)removing)
        return;
    if (FindEffect(pl, EF_POISONED, (uint8_t *)&found))
        KnockOut(pl, STATUS_DEAD, (int32_t)MsgDiesFromPoison);
    EffectAddSuppressed = 1;
    RemoveEffect(pl, EF_SLOW_POISON, NULL);
    EffectAddSuppressed = 0;
}

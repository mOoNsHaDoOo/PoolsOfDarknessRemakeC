/* free_player.c - module m2b2ea ($2B2EA-$2B408) of the original program.
 *
 * Gives back to their pools the records of a character leaving the
 * game: combat turn block, items (with the contents of bundles),
 * effects, and the character itself.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct MemPool CombatTurnPool;    /* $75F30 */
extern struct MemPool ItemPool;          /* $76AE0 */
extern struct MemPool EffectPool;        /* $775A2 */
extern struct MemPool PlayerPool;        /* $772D2 */
extern struct Item *FreeingItem;           /* $779C8 item being freed */

extern __far char MsgDisposingNil[];     /* $2B3F2 */

#define IT_BUNDLE    0x49               /* 'I': items inside, chained by contents */

/*
 * FreePlayer   [$2b2ea]
 * Frees the character *ppl and sets *ppl to NULL.  A null ppl only gets
 * a message (and is used all the same).
 */
void FreePlayer(struct Player **ppl)
{
    struct Item *inside, *it;
    struct Effect *effect, *next;

    if (ppl == NULL)
        ShowStatus((int32_t)MsgDisposingNil);
    if ((*ppl)->turn != NULL)
        PoolFree((int32_t)(*ppl)->turn, sizeof(struct CombatTurn), (uint8_t *)&CombatTurnPool);

    for (FreeingItem = (*ppl)->items; FreeingItem != NULL; ) {
        if (FreeingItem->type == IT_BUNDLE) {
            inside = FreeingItem->contents;
            for (LoopCounter = 1; LoopCounter <= (int16_t)FreeingItem->quantity; LoopCounter++) {
                if (inside != NULL) {
                    it = inside;
                    inside = inside->contents;
                    PoolFree((int32_t)it, sizeof(struct Item), (uint8_t *)&ItemPool);
                }
            }
        }
        it = FreeingItem;
        FreeingItem = FreeingItem->next;
        PoolFree((int32_t)it, sizeof(struct Item), (uint8_t *)&ItemPool);
    }
    (*ppl)->items = NULL;

    for (effect = (*ppl)->effects; effect != NULL; effect = next) {
        next = effect->next;
        PoolFree((int32_t)effect, sizeof(struct Effect), (uint8_t *)&EffectPool);
    }
    PoolFree((int32_t)*ppl, sizeof(struct Player), (uint8_t *)&PlayerPool);
    *ppl = NULL;
}

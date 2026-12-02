/* spiritual_hammer.c - module m2446a ($2446A-$245F0) of the original program.
 *
 * Effect handler of the spiritual hammer: the cleric gets a magic hammer
 * item while the spell lasts.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t ItemPool;                  /* $76AE0 pool of the item records */

extern __far char MsgGainsAnItem[];     /* $245E2 */

#define MAX_ITEMS          16
#define ITEM_RECORD_SIZE   0x46

/* the hammer: item type 6 (hammer) whose last name word is "spiritual" */
#define ITEM_HAMMER        6
#define NAME_HAMMER        6
#define NAME_SPIRITUAL     0x79
#define HAMMER_BONUS       1
#define EF_HAMMER_ITEM     0x17     /* item effect: spiritual hammer */
#define ITEM_EFFECT_PASSIVE 0x80


/*
 * SpiritualHammerEffect   [$2446a]
 * On removal the hammer disappears.  Otherwise, if the cleric has no
 * hammer yet and room for an item, one is made and readied (when no
 * weapon is readied).  The stats are recomputed in any case.
 */
void SpiritualHammerEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Item *it;
    struct Player *saved;
    int8_t found = 0;

    for (it = pl->items; it != NULL && !found; ) {
        if (it->type == ITEM_HAMMER && it->name_word[2] == NAME_SPIRITUAL)
            found = 1;
        else
            it = it->next;
    }
    if ((uint8_t)removing && it != NULL)
        DestroyItem(pl, (struct Player *)it);

    if (!(uint8_t)removing && !found && pl->item_count < MAX_ITEMS) {
        PoolAlloc((uint8_t *)&it, ITEM_RECORD_SIZE, &ItemPool);
        ClearMem((int32_t)it, ITEM_RECORD_SIZE);
        it->type = ITEM_HAMMER;
        it->name_word[1] = NAME_HAMMER;
        it->name_word[2] = NAME_SPIRITUAL;
        it->bonus = HAMMER_BONUS;
        it->spell_slot[2] = EF_HAMMER_ITEM;
        it->spell_slot[3] = ITEM_EFFECT_PASSIVE;
        GiveItemCopy(pl, (struct Player *)it);
        PoolFree((int32_t)it, ITEM_RECORD_SIZE, &ItemPool);

        /* find the copy the cleric now carries (same test, other order) */
        it = pl->items;
        found = 0;
        while (it != NULL && !found) {
            if (it->name_word[2] == NAME_SPIRITUAL && it->type == ITEM_HAMMER)
                found = 1;
            else
                it = it->next;
        }
        saved = CurrentPlayer;
        CurrentPlayer = pl;
        if (it != NULL && pl->readied[0] == NULL) {
            ToggleReadyItem((struct Player *)it);
            it->readied = 1;
        }
        CurrentPlayer = saved;
        PlayerMessage(pl, (uint8_t *)MsgGainsAnItem, 10, 1);
    }
    RecalcStats(pl);
}

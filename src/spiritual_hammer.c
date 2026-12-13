/* spiritual_hammer.c - module m2446a ($2446A-$245F0) of the original program.
 *
 * Effect handler of the spiritual hammer: the cleric gets a magic hammer
 * item while the spell lasts.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgGainsAnItem[];     /* $245E2 */

/* the hammer: item type 6 (hammer) whose last name word is "spiritual" */
#define IT_HAMMER          6
#define NAME_HAMMER        6
#define NAME_SPIRITUAL     0x79
#define HAMMER_BONUS       1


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
        if (it->type == IT_HAMMER && it->name_word[2] == NAME_SPIRITUAL)
            found = 1;
        else
            it = it->next;
    }
    if ((uint8_t)removing && it != NULL)
        DestroyItem(pl, it);

    if (!(uint8_t)removing && !found && pl->item_count < MAX_ITEMS) {
        PoolAlloc(&it, ITEM_SIZE, &ItemPool);
        ClearMem(it, ITEM_SIZE);
        it->type = IT_HAMMER;
        it->name_word[1] = NAME_HAMMER;
        it->name_word[2] = NAME_SPIRITUAL;
        it->bonus = HAMMER_BONUS;
        it->spell_slot[2] = EF_CARRIES_SPIRITUAL_HAMMER;
        it->spell_slot[3] = EFFECT_PASSIVE;
        GiveItemCopy(pl, it);
        PoolFree(it, ITEM_SIZE, &ItemPool);

        /* find the copy the cleric now carries (same test, other order) */
        it = pl->items;
        found = 0;
        while (it != NULL && !found) {
            if (it->name_word[2] == NAME_SPIRITUAL && it->type == IT_HAMMER)
                found = 1;
            else
                it = it->next;
        }
        saved = CurrentPlayer;
        CurrentPlayer = pl;
        if (it != NULL && pl->readied[RD_WEAPON] == NULL) {
            ToggleReadyItem(it);
            it->readied = 1;
        }
        CurrentPlayer = saved;
        PlayerMessage(pl, MsgGainsAnItem, PANEL_MESSAGE_ROW, 1);
    }
    RecalcStats(pl);
}

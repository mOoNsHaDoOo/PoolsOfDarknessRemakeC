/* remove_curse.c - module m41876 ($41876-$4194A) of the original program.
 *
 * Remove curse: the curse effect, otherwise the first cursed item of the
 * target (it can be unreadied).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define EF_CURSE_2B        0x2b     /* effect $2B, removed first */
#define EF_ITEM_PASSIVE    0x7f     /* handler call: the passive effect of an item */
#define SLOT_PASSIVE_BIT   0x80     /* Item.spell_slot[3]: the effect works while readied */


extern __far char MsgUncursed[];        /* $41926 */
extern __far char MsgItemUncursed[];    /* $41933 */

/*
 * RemoveCurse   [$41876]
 * The cursed item found is unreadied; when it has a passive effect, the
 * effect is taken away and all the abilities are computed again.
 * The item keeps its cursed flag.
 */
void RemoveCurse(void)
{
    Item *it;
    int8_t found;
    int8_t ability;

    if (CureEffect(FirstSpellTarget, EF_CURSE_2B)) {
        ShowCombatHit(FirstSpellTarget, 1, (uint8_t *)MsgUncursed);
        return;
    }
    found = 0;
    for (it = FirstSpellTarget->items; it != NULL && !found; it = it->next) {
        if (!it->cursed)
            continue;
        found = 1;
        it->readied = 0;
        if (it->spell_slot[3] & SLOT_PASSIVE_BIT) {
            EffectHandlersDisabled = 1;
            /* the passive handler gets the item in place of an effect */
            CallEffectHandler(EF_ITEM_PASSIVE, FirstSpellTarget, (struct Effect *)it, 1);
            for (ability = AB_STR; ability <= AB_CHA; ability++)
                RecomputeStat(FirstSpellTarget, ability);
        }
    }
    if (found)
        ShowCombatHit(FirstSpellTarget, 1, (uint8_t *)MsgItemUncursed);
}

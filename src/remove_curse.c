/* remove_curse.c - module m41876 ($41876-$4194A) of the original program.
 *
 * Remove curse: cures a strength drain (EF_STRENGTH_DRAIN) of the target,
 * otherwise frees its first cursed item (it can be unreadied).
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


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

    if (CureEffect(FirstSpellTarget, EF_STRENGTH_DRAIN)) {     /* a strength drain goes first */
        ShowCombatHit(FirstSpellTarget, 1, MsgUncursed);
        return;
    }
    found = 0;
    for (it = FirstSpellTarget->items; it != NULL && !found; it = it->next) {
        if (!it->cursed)
            continue;
        found = 1;
        it->readied = 0;
        if (it->spell_slot[3] & EFFECT_PASSIVE) {
            EffectHandlersDisabled = 1;
            /* the passive handler gets the item in place of an effect */
            CallEffectHandler(EF_ITEM_POWER, FirstSpellTarget, (struct Effect *)it, 1);
            for (ability = AB_STR; ability <= AB_CHA; ability++)
                RecomputeStat(FirstSpellTarget, ability);
        }
    }
    if (found)
        ShowCombatHit(FirstSpellTarget, 1, MsgItemUncursed);
}

/* apply_spell_effect.c - module m23ab6 ($23AB6-$23B9E) of the original
 * program.
 *
 * A spell (or a power working like one) gives an effect to a character.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t IncomingEffect;            /* $77702: the effect arriving; 0 when cancelled */

extern __far char MsgIsUnaffected[];    /* $23B90 */

#define SAVE_NEGATES    1               /* save_kind: a successful save avoids the effect */
#define EV_SPELL        9               /* TriggerEvent: a spell reaches the character */

/*
 * ApplySpellEffect   [$23ab6]
 * The effects of the character may cancel the incoming effect (magic
 * resistance, globes, ...), and so does a successful saving throw (saved)
 * when save_kind negates it.  Otherwise a lasting effect of the same type
 * is replaced by the new one, and message (if any) is shown.
 */
void ApplySpellEffect(Player *pl, int16_t type, int16_t duration, int16_t param, int16_t call_on_remove,
                      int16_t save_kind, int16_t saved, uint8_t *message)
{
    uint8_t t = (uint8_t)type;
    Player *eff;

    IncomingEffect = t;
    TriggerEvent(EV_SPELL, (uint8_t *)&pl);
    if (!IncomingEffect || ((int8_t)saved && (int8_t)save_kind == SAVE_NEGATES)) {
        PlayerMessage(pl, (uint8_t *)MsgIsUnaffected, 10, 1);
        return;
    }
    /* the effect already there is replaced, unless it is permanent */
    if (FindEffect(pl, IncomingEffect, (uint8_t *)&eff) &&
        ((struct Effect *)eff)->duration != 0)
        RemoveEffect(pl, t, eff);
    AddEffect(pl, t, duration, (uint8_t)param, (int8_t)call_on_remove);
    if (message != NULL && *message != '\0') {
        ShowCombatHit(pl, 1, message);
        ClearMessageArea();
    }
}

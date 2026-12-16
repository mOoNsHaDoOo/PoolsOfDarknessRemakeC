/* spell_disintegrate.c - module m43482 ($43482-$4355E) of the original program.
 *
 * The magic-user spell Disintegrate: a target that fails its saving throw
 * dies and everything he carries is destroyed.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DMG_DISINTEGRATE  (DMG_DEATH | DMG_MAGIC)  /* DamageType */


extern __far char MsgDisintegrates[];    /* $43534 */
extern __far char MsgUnaffectedSaved[];  /* $43542 */
extern __far char MsgUnaffected[];       /* $43550, same text */

/*
 * SpellDisintegrate   [$43482]
 * EVENT_SPELL_REACHES may cancel the spell (DamageAmount cleared, e.g. by
 * a protection); otherwise a failed saving throw against spells kills the
 * target and destroys all his items.
 */
void SpellDisintegrate(void)
{
    struct Player *target;

    DamageType = DMG_DISINTEGRATE;
    target = FirstSpellTarget;
    DamageAmount = 0xff;
    TriggerEvent(EVENT_SPELL_REACHES, &target);
    if (DamageAmount == 0) {
        PlayerMessage(target, MsgUnaffected, PANEL_MESSAGE_ROW, 1);
    } else if (SavingThrow(target, SAVE_VS_SPELL, 0)) {
        PlayerMessage(target, MsgUnaffectedSaved, PANEL_MESSAGE_ROW, 1);
    } else {
        KnockOut(target, STATUS_DEAD, MsgDisintegrates);
        while (target->items != NULL)
            DestroyItem(target, target->items);
    }
}

/* spell_disintegrate.c - module m43482 ($43482-$4355E) of the original program.
 *
 * The magic-user spell Disintegrate: a target that fails its saving throw
 * dies and everything he carries is destroyed.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DAMAGE_DISINTEGRATE  0x48     /* DamageType */
#define SAVE_VS_SPELL        4        /* index of Player.saving_throw */

extern uint16_t DamageType;
extern int16_t  DamageAmount;

extern __far char MsgDisintegrates[];    /* $43534 */
extern __far char MsgUnaffectedSaved[];  /* $43542 */
extern __far char MsgUnaffected[];       /* $43550, same text */

/*
 * SpellDisintegrate   [$43482]
 * Event 9 (a target is hit) may cancel the damage, e.g. by a protection.
 */
void SpellDisintegrate(void)
{
    struct Player *target;

    DamageType = DAMAGE_DISINTEGRATE;
    target = FirstSpellTarget;
    DamageAmount = 0xff;
    TriggerEvent(9, (uint8_t *)&target);
    if (DamageAmount == 0) {
        PlayerMessage(target, (uint8_t *)MsgUnaffected, 10, 1);
    } else if (SavingThrow(target, SAVE_VS_SPELL, 0)) {
        PlayerMessage(target, (uint8_t *)MsgUnaffectedSaved, 10, 1);
    } else {
        KnockOut(target, STATUS_DEAD, (int32_t)MsgDisintegrates);
        while (target->items != NULL)
            DestroyItem(target, (struct Player *)target->items);   /* (item) */
    }
}

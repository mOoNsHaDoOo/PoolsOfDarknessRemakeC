/* spell_flesh_to_stone.c - module m436F4 ($436F4-$43768) of the original program.
 *
 * The magic-user spell Flesh to Stone.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

#define DAMAGE_PETRIFY   0x40     /* DamageType */
#define SAVE_VS_SPELL    4

extern uint16_t DamageType;
extern int16_t  DamageAmount;

extern __far char MsgTurnedToStone3[];    /* $43754 */

/*
 * SpellFleshToStone   [$436f4]
 * The target is petrified unless an event cancels the damage or he saves.
 */
void SpellFleshToStone(void)
{
    struct Player *target;

    DamageType = DAMAGE_PETRIFY;
    target = FirstSpellTarget;
    DamageAmount = 0xff;
    TriggerEvent(9, (uint8_t *)&target);
    if (DamageAmount != 0 && !SavingThrow(target, SAVE_VS_SPELL, 0))
        KnockOut(target, STATUS_PETRIFIED, (int32_t)MsgTurnedToStone3);
}

/* spell_fumble.c - module m42b18 ($42B18-$42BEE) of the original program.
 *
 * Fumble: the target is befuddled (clumsy), or only slowed if he saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_FUMBLE    0x56
#define SAVE_VS_SPELL   4       /* index of Player.saving_throw */

extern int16_t DamageType;              /* $76AD2 */

extern __far char MsgIsClumsy[];        /* $42BDA */
extern __far char MsgFumbleSlowed[];    /* $42BE4 */

/*
 * SpellFumble   [$42b18]
 * The handler of the effect is called at once.
 */
void SpellFumble(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    DamageType = 0x40;
    if (!SavingThrow(target, SAVE_VS_SPELL, 0)) {
        ApplySpellEffect(target, EF_BEFUDDLED, SpellDuration(SPELL_FUMBLE), 0, 0, 0, 0,
                         (uint8_t *)MsgIsClumsy);
        if (FindEffect(target, EF_BEFUDDLED, (uint8_t *)&found))
            CallEffectHandler(EF_BEFUDDLED, target, NULL, 0);
    } else {
        ApplySpellEffect(target, EF_SLOWED, SpellDuration(SPELL_FUMBLE), 0, 0, 0, 0,
                         (uint8_t *)MsgFumbleSlowed);
        if (FindEffect(target, EF_SLOWED, (uint8_t *)&found))
            CallEffectHandler(EF_SLOWED, target, NULL, 0);
    }
}

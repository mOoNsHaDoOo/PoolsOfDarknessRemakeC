/* spell_fumble.c - module m42b18 ($42B18-$42BEE) of the original program.
 *
 * Fumble: the target is befuddled (clumsy), or only slowed if he saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsClumsy[];        /* $42BDA */
extern __far char MsgFumbleSlowed[];    /* $42BE4 */

/*
 * SpellFumble   [$42b18]
 * The target saves against spells: failing, he is befuddled (clumsy),
 * otherwise slowed, for the spell's duration; when the effect is in
 * place its handler is called at once.  DamageType is set to $40
 * (DMG_DEATH, written as a number) and left so.
 */
void SpellFumble(void)
{
    Player *target = FirstSpellTarget;
    Effect *found;

    DamageType = 0x40;
    if (!SavingThrow(target, SAVE_VS_SPELL, 0)) {
        ApplySpellEffect(target, EF_BEFUDDLED, SpellDuration(SP_FUMBLE), 0, 0, 0, 0,
                         MsgIsClumsy);
        if (FindEffect(target, EF_BEFUDDLED, &found))
            CallEffectHandler(EF_BEFUDDLED, target, NULL, 0);
    } else {
        ApplySpellEffect(target, EF_SLOWED, SpellDuration(SP_FUMBLE), 0, 0, 0, 0,
                         MsgFumbleSlowed);
        if (FindEffect(target, EF_SLOWED, &found))
            CallEffectHandler(EF_SLOWED, target, NULL, 0);
    }
}

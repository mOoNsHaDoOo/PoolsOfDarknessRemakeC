/* spell_entangle.c - module m42648 ($42648-$426D8) of the original program.
 *
 * Entangle: outside the dungeon areas every target is entangled (the
 * befuddled effect) unless he saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define SPELL_ENTANGLE  0x4e
#define SAVE_VS_SPELL   4       /* index of Player.saving_throw */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t AreaSpell;               /* $76C53 */

extern __far char MsgIsEntangled[];     /* $426CA */

/*
 * SpellEntangle   [$42648]
 */
void SpellEntangle(void)
{
    uint8_t i;
    Player *target;
    int8_t saved;

    AreaSpell = 1;
    if (GameVars->dungeon_area == 0) {
        for (i = 1; i <= SpellTargetCount; i++) {
            if (SpellTargets[i] == NULL)
                continue;
            target = SpellTargets[i];
            saved = SavingThrow(target, SAVE_VS_SPELL, 0);
            ApplySpellEffect(target, EF_BEFUDDLED, SpellDuration(SPELL_ENTANGLE), 0, 0, 1, saved,
                             (uint8_t *)MsgIsEntangled);
        }
    }
    AreaSpell = 0;
}

/* spell_entangle.c - module m42648 ($42648-$426D8) of the original program.
 *
 * Entangle: outside the dungeon areas every target is entangled (the
 * befuddled effect) unless he saves.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char MsgIsEntangled[];     /* $426CA */

/*
 * SpellEntangle   [$42648]
 * Entangle: outside dungeons only, each target that fails a saving throw
 * against spells is entangled; in a dungeon nothing happens.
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
            ApplySpellEffect(target, EF_BEFUDDLED, SpellDuration(SP_ENTANGLE), 0, 0, 1, saved,
                             MsgIsEntangled);
        }
    }
    AreaSpell = 0;
}

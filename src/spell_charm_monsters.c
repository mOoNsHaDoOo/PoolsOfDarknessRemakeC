/* spell_charm_monsters.c - module m42722 ($42722-$42798) of the original program.
 *
 * Charm monsters: the charm handler is called at once for every target
 * charmed.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */

extern __far char MsgMonsterCharmed[];  /* $4278C */

/*
 * SpellCharmMonsters   [$42722]
 */
void SpellCharmMonsters(void)
{
    uint8_t i;
    Effect *charm;

    AffectSpellTargets(0, (int32_t)MsgMonsterCharmed);
    for (i = 1; i <= SpellTargetCount; i++) {
        if (FindEffect(SpellTargets[i], EF_CHARMED, (uint8_t *)&charm))
            CallEffectHandler(EF_CHARMED, SpellTargets[i], (Player *)charm, 0);
    }
}

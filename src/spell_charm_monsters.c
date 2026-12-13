/* spell_charm_monsters.c - module m42722 ($42722-$42798) of the original program.
 *
 * Charm monsters: the charm handler is called at once for every target
 * charmed.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"


extern __far char MsgMonsterCharmed[];  /* $4278C */

/*
 * SpellCharmMonsters   [$42722]
 * Charms the targets that fail their saving throw, then runs the charm
 * handler of each charmed target at once (it changes side).
 */
void SpellCharmMonsters(void)
{
    uint8_t i;
    Effect *charm;

    AffectSpellTargets(0, MsgMonsterCharmed);
    for (i = 1; i <= SpellTargetCount; i++) {
        if (FindEffect(SpellTargets[i], EF_CHARMED, &charm))
            CallEffectHandler(EF_CHARMED, SpellTargets[i], charm, 0);
    }
}

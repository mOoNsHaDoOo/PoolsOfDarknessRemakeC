/* spell_snake_charm.c - module m40d80 ($40D80-$40E26) of the original program.
 *
 * Snake charm: charms snakes of the party list (creature flag $10) up to
 * as many hit points as the caster has.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define CREATURE_SNAKE  0x10    /* Player.creature_flags */
#define EF_SNAKE_CHARMED  0x33  /* effect $33: already charmed */

extern Player *SpellTargets[];          /* $757EE targets of the spell, from [1] */
extern uint8_t SpellTargetCount;        /* $76C52 */
extern uint8_t SpellWorkA;              /* $77B7A work byte of the spells */
#define CharmHitPoints  SpellWorkA       /* hit points still charmable */

extern __far char FmtSnakeCharmIsEffect[]; /* $40E20 "is %s" */

/*
 * SpellSnakeCharm   [$40d80]
 * The targets are chosen here, in the order of the list (PartyList: the
 * combatants in combat).
 */
void SpellSnakeCharm(void)
{
    Player *pl;
    Effect *found;

    CharmHitPoints = CurrentPlayer->hp;
    SpellTargetCount = 0;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if ((pl->creature_flags & CREATURE_SNAKE) && pl->active &&
            !FindEffect(pl, EF_SNAKE_CHARMED, (uint8_t *)&found) &&
            pl->hp <= CharmHitPoints) {
            CharmHitPoints -= pl->hp;
            SpellTargetCount++;
            SpellTargets[SpellTargetCount] = pl;
        }
    }
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 0,
                        FormatText((int32_t)FmtSnakeCharmIsEffect, (int32_t)EffectNames[EF_CHARMED]));
}

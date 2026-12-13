/* spell_friends.c - module m409e6 ($409E6-$40A2C) of the original program.
 *
 * Friends: the effect gets 2d4 as parameter (charisma bonus); the
 * caster's charisma is computed again.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgIsFriendly[];      /* $40A20 */

/*
 * SpellFriends   [$409e6]
 * Friends: the effect with 2d4 as level argument, then the caster's
 * charisma is recomputed.
 */
void SpellFriends(void)
{
    ApplySpellToTargets(CastingSpell, RollDice(2, 4), 1, 0, 0, MsgIsFriendly);
    RecomputeStat(CurrentPlayer, AB_CHA);
}

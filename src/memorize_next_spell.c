/* memorize_next_spell.c - module m12e80 ($12E80-$12F56) of the original
 * program.
 *
 * While the party rests, a character memorizes his selected spells one at
 * a time.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgHasMemorized[];    /* $12F48 */

extern uint8_t FixingInCamp;              /* $75B11 the rest comes from "Fix" (no studying) */

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* selected, not memorized yet */
#define SPELL_ID_MASK    0x7f

/*
 * MemorizeNextSpell   [$12e80]
 * When *learned is 0, the first selected spell is memorized (with a
 * message) and *learned is set; the next selected spell found then stops
 * the search and its level is returned (the time it needs).  Returns 0
 * when nothing is left, during "Fix" and for an inactive character.
 */
int8_t MemorizeNextSpell(struct Player *pl, uint8_t *learned)
{
    uint8_t next_level = 0;
    uint8_t i;

    if (FixingInCamp)
        return 0;
    if (!pl->active)
        return 0;
    for (i = 0; i < MEMORIZED_SIZE && next_level == 0; i++) {
        if (!(pl->memorized[i] & SPELL_SELECTED))
            continue;
        if (*learned) {
            next_level = SpellTable[pl->memorized[i] & SPELL_ID_MASK].spell_level;
        } else {
            pl->memorized[i] -= SPELL_SELECTED;
            PrintRestTime(0);
            CastSpellMessage(pl, (int32_t)MsgHasMemorized, pl->memorized[i]);
            *learned = 1;
        }
    }
    return next_level;
}

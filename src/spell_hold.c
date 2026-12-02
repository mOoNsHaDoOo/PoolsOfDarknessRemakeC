/* spell_hold.c - module m40c3a ($40C3A-$40C96) of the original program.
 *
 * Hold person / hold monster: the fewer the targets, the harder the
 * saving throw.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

/* SAS/C built-in (as <dos.h>, which clashes with pod_types.h): the value
 * a register holds at this point */
extern int32_t __builtin_getreg(int);
#define getreg __builtin_getreg
#define REG_D2 2

#define SPELL_HOLD_PERSON  0x17

extern uint8_t SpellTargetCount;        /* $76C52 */

extern __far char MsgIsHeld[];          /* $40C8E */

/*
 * SpellHold   [$40c3a]
 * Saving throw modifier -3 against a single target (-2 for hold person),
 * -1 for two, 0 for three.  With no target or more than three the
 * original passes whatever its register D2 held on entry (sic): taken
 * here with getreg().
 */
void SpellHold(void)
{
    int8_t modifier = (int8_t)getreg(REG_D2);

    switch (SpellTargetCount) {
    case 1:
        modifier = (CastingSpell == SPELL_HOLD_PERSON) ? -2 : -3;
        break;
    case 2:
        modifier = -1;
        break;
    case 3:
        modifier = 0;
        break;
    }
    AffectSpellTargets(modifier, (int32_t)MsgIsHeld);
}

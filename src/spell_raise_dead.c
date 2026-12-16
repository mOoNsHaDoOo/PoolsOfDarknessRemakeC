/* spell_raise_dead.c - module m424c8 ($424C8-$42584) of the original program.
 *
 * Flame strike (6d8) and raise dead.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char NoMsgFlameStrike[];   /* $424FC "" */
extern __far char MsgIsRaised[];        /* $4257A */

/*
 * SpellFlameStrike   [$424c8]
 * 6d8 damage, damage type 9 (DMG_FIRE | DMG_MAGIC).
 */
void SpellFlameStrike(void)
{
    AreaSpell = 1;
    ApplySpellToTargets(CastingSpell, 0, 0, RollDamageDice(6, 8), 9, NoMsgFlameStrike);
}

/*
 * SpellRaiseDead   [$424fe]
 * A dead (or animated) character with some constitution left, not an elf
 * (RACE_ELF), stands up with 1 hit point and one point of constitution
 * less; his poison is removed quietly.
 */
void SpellRaiseDead(void)
{
    Player *target = FirstSpellTarget;

    if ((target->status == STATUS_DEAD || target->status == STATUS_ANIMATED) &&
        target->ability[AB_CON].base != 0 && target->race != RACE_ELF) {
        EffectAddSuppressed = 1;
        RemoveEffect(target, EF_POISONED, NULL);
        EffectAddSuppressed = 0;
        target->status = STATUS_OKAY;
        target->active = 1;
        target->ability[AB_CON].base--;
        RecomputeStat(target, AB_CON);
        target->hp = 1;
        PlayerMessage(target, MsgIsRaised, PANEL_MESSAGE_ROW, 1);
    }
}

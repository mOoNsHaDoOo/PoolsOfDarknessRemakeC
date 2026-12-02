/* spell_sticks_to_snakes.c - module m422e8 ($422E8-$42410) of the original program.
 *
 * The poison attack of a monster, and sticks to snakes.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

#define EF_POISON_ATTACK  0x40  /* handler: the poison of the attack */
#define EVENT_ATTACKED    9     /* TriggerEvent: the target is attacked */

extern uint8_t IncomingEffect;          /* $77702 effect the event may stop */

extern __far char NoMsgPoison[];        /* $42360 "" */
extern __far char NoMsgSnakes[];        /* $423FC "" */
extern __far char MsgSmashesFlat[];     /* $423FD */

/*
 * SpellPoison   [$422e8]
 * Only in combat (the caster has a turn block).  The target of the
 * caster's turn gets the event; unless it stopped the poison, the poison
 * handler is called (with the caster).  Damage type 8.
 */
void SpellPoison(void)
{
    Player *target;

    if (CurrentPlayer->turn == NULL)
        return;
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 8, (int32_t)NoMsgPoison);
    target = CurrentPlayer->turn->target;
    IncomingEffect = EF_POISON_ATTACK;
    TriggerEvent(EVENT_ATTACKED, (uint8_t *)&target);
    if (IncomingEffect == EF_POISON_ATTACK)
        CallEffectHandler(EF_POISON_ATTACK, CurrentPlayer, NULL, 0);
}

/*
 * SpellSticksToSnakes   [$42362]
 * A target of 6 hit dice or more smashes the snakes (if he can move).
 */
void SpellSticksToSnakes(void)
{
    Effect *snakes;

    if (FirstSpellTarget->highest_level < 6) {
        ApplySpellToTargets(CastingSpell, (uint8_t)SpellCasterLevel(CastingSpell, 1), 0, 0, 8,
                            (int32_t)NoMsgSnakes);
        if (FindEffect(FirstSpellTarget, EF_HARRASSED_BY_SNAKES, (uint8_t *)&snakes))
            CallEffectHandler(EF_HARRASSED_BY_SNAKES, FirstSpellTarget, (Player *)snakes, 0);
    } else if (!IsHelpless(FirstSpellTarget)) {
        PlayerMessage(FirstSpellTarget, (uint8_t *)MsgSmashesFlat, 10, 1);
    }
}

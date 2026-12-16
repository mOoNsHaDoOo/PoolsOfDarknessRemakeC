/* spell_sticks_to_snakes.c - module m422e8 ($422E8-$42410) of the original program.
 *
 * The poison attack of a monster, and sticks to snakes.
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"


extern __far char NoMsgPoison[];        /* $42360 "" */
extern __far char NoMsgSnakes[];        /* $423FC "" */
extern __far char MsgSmashesFlat[];     /* $423FD */

/*
 * SpellPoison   [$422e8]
 * Only in combat (the caster has a turn block).  The target of the
 * caster's turn gets the event; unless it stopped the poison, the poison
 * handler is called (with the caster).  The damage type 8 passed to
 * ApplySpellToTargets has no effect: with no damage it sets DamageType
 * to 0.
 */
void SpellPoison(void)
{
    Player *target;

    if (CurrentPlayer->turn == NULL)
        return;
    ApplySpellToTargets(CastingSpell, 0, 0, 0, 8, NoMsgPoison);
    target = CurrentPlayer->turn->target;
    IncomingEffect = EF_POISON_ATTACK;
    TriggerEvent(EVENT_SPELL_REACHES, &target);
    if (IncomingEffect == EF_POISON_ATTACK)
        CallEffectHandler(EF_POISON_ATTACK, CurrentPlayer, NULL, 0);
}

/*
 * SpellSticksToSnakes   [$42362]
 * A target below level 6 (highest_level) gets the snakes effect, with
 * the caster's level as parameter, and its handler is called at once; a
 * target of level 6 or more smashes the snakes (a message only, and only
 * if he is not helpless).  As in SpellPoison the damage type 8 is unused.
 */
void SpellSticksToSnakes(void)
{
    Effect *snakes;

    if (FirstSpellTarget->highest_level < 6) {
        ApplySpellToTargets(CastingSpell, (uint8_t)SpellCasterLevel(CastingSpell, 1), 0, 0, 8,
                            NoMsgSnakes);
        if (FindEffect(FirstSpellTarget, EF_HARRASSED_BY_SNAKES, &snakes))
            CallEffectHandler(EF_HARRASSED_BY_SNAKES, FirstSpellTarget, snakes, 0);
    } else if (!IsHelpless(FirstSpellTarget)) {
        PlayerMessage(FirstSpellTarget, MsgSmashesFlat, PANEL_MESSAGE_ROW, 1);
    }
}

/* snakes_effect.c - module m23fae ($23FAE-$240E0) of the original program.
 *
 * The first effect handlers.  An effect handler is called (through
 * EffectHandlers, see effect_handlers.c) with the creature, its effect
 * record and a flag: 0 when the game asks the effect to act (an event of
 * the combat: an attack, a spell, a saving throw...), 1 when the effect
 * is being removed.  Here: cancelling the damage of the incoming attack,
 * bless, curse, prayer and the snakes that keep a creature busy.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage (bit mask) */
extern uint8_t IncomingEffect;    /* $77702 effect the attack or spell would cause */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t  MoraleValue;  /* $76961 morale bonus (bless +5, curse -5) */
extern __far char MsgFightingSnakes[];   /* $240C8 */

/*
 * CancelIncomingEffect   [$23fae]
 * Cancels the damage of the incoming attack and its effect: any effect
 * (kind 0) or only the effect of that kind.
 */
void CancelIncomingEffect(int16_t kind)
{
    if ((uint8_t)kind == 0 || IncomingEffect == (uint8_t)kind) {
        DamageAmount = 0;
        IncomingEffect = 0;
    }
}

/*
 * AddEffectUnlessSuppressed   [$23fd0]
 * Adds an effect (removed through its handler) unless effects are being
 * removed quietly (EffectAddSuppressed); returns whether it was added.
 */
int8_t AddEffectUnlessSuppressed(struct Player *pl, int16_t type, int16_t param, int16_t duration)
{
    int8_t added;

    if (EffectAddSuppressed) {
        added = 0;
    } else {
        added = 1;
        AddEffect(pl, (uint8_t)type, duration, (uint8_t)param, 1);
    }
    return added;
}

/*
 * CancelDamageOfType   [$2400e]
 * The creature is immune to the kinds of damage in the mask.
 */
void CancelDamageOfType(int16_t kinds)
{
    if (kinds & DamageType)
        CancelIncomingEffect(0);
}

/*
 * EndTurnEffect   [$24020]
 * Handler of the effects that make the creature lose its turn.
 */
void EndTurnEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    ResetCombatTurn(pl);
}

/*
 * AddSaveAndHitBonus   [$2402c]
 * Prayer on the allies: +1 to saving throws and to hit.
 */
void AddSaveAndHitBonus(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        SaveRollValue++;
        HitRollValue++;
    }
}

/*
 * BlessEffect   [$2403c]
 * +5 morale and +1 to hit.
 */
void BlessEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        MoraleValue += 5;
        HitRollValue++;
    }
}

/*
 * CurseEffect   [$2404c]
 * -5 morale (not below 0) and -1 to hit.
 */
void CurseEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        if (MoraleValue < 5)
            MoraleValue = 0;
        else
            MoraleValue -= 5;
        HitRollValue--;
    }
}

/*
 * SnakesEffect   [$24072]
 * The creature fights the snakes instead of acting: its attacks of the
 * round kill as many snakes (ef->param); when none is left the effect
 * ends.
 */
void SnakesEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    uint8_t attacks = pl->attacks[0] + pl->attacks[1];

    if (ef->param > attacks)
        ef->param -= attacks;
    else
        RemoveEffect(pl, EF_HARRASSED_BY_SNAKES, NULL);
    ShowCombatHit(pl, 1, (uint8_t *)MsgFightingSnakes);
    ClearMessageArea();
    ResetCombatTurn(pl);
}

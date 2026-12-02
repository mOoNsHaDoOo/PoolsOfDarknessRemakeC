/* effects_misc.c - module m240e0 ($240E0-$243FC) of the original program.
 *
 * Effect handlers (creature, effect record, removing flag; see
 * snakes_effect.c): dispelling evil, protection from evil and good,
 * resistance to cold and fire, charm, barkskin, slow poison, shield,
 * silence.  During an attack or a spell CurrentPlayer is the attacker or
 * caster and the handler belongs to the creature being attacked.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage (DMG_* bits) */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern uint8_t  MoraleValue;  /* $76961 morale bonus */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t GameMode;          /* $75B12 GM_* */

extern __far char FmtIsSilenced[];      /* $243F6 "is <effect name>" */

/* kinds of damage (DamageType) */
#define DMG_FIRE         0x01
#define DMG_COLD         0x02
#define DMG_ELECTRICITY  0x04
#define DMG_MAGIC        0x08   /* a spell (barkskin helps against the rest) */

/* creature flags */
#define CREATURE_EVIL           0x01    /* creature_flags: dispel evil hits it */
#define CREATURE2_GIANT_CLASS   0x04    /* creature_flags2 */

/* alignments (Player.alignment): lawful/neutral/chaotic good, neutral, evil */
#define AL_LAWFUL_GOOD     0
#define AL_LAWFUL_EVIL     2
#define AL_NEUTRAL_GOOD    3
#define AL_NEUTRAL_EVIL    5
#define AL_CHAOTIC_GOOD    6
#define AL_CHAOTIC_EVIL    8

/* the charm effect parameter: bit 7 the side of the charmer, bit 6 the
 * side the creature had, bit 5 the creature has changed side */
#define CHARM_SIDE_CHANGED  0x20
#define CHARM_OLD_SIDE      0x40
#define CHARM_NEW_SIDE      0x80

#define CONTROL_NPC         0x80        /* Player.control: not a player character */
#define CONTROL_CHARMED     0xb3

#define AC_SHIELD_SPELL     0x39        /* encoded armour class of the shield spell */
#define SPELL_MAGIC_MISSILE 0x0f

/* effect types used here */
#define EF_SLOW_POISON_DAMAGE  0x1a

/*
 * DispellingEvilEffect   [$240e0]
 * An evil attacker has -7 to hit.
 */
void DispellingEvilEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (CurrentPlayer->creature_flags & CREATURE_EVIL))
        HitRollValue -= 7;
}

/*
 * ImmuneElectricityEffect   [$240fc]
 */
void ImmuneElectricityEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing)
        CancelDamageOfType(DMG_ELECTRICITY);
}

/*
 * EffectToHitPlus1Flag2Bit2   [$2410e]
 * +1 to hit when the creature's target has bit 2 of creature_flags2
 * (only in combat).
 */
void EffectToHitPlus1Flag2Bit2(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if (!(uint8_t)removing) {
        ActionTarget = pl->turn->target;
        if (ActionTarget->creature_flags2 & CREATURE2_GIANT_CLASS)
            HitRollValue++;
    }
}

/*
 * ProtFromEvilEffect   [$24148]
 * Against an evil attacker: +2 to the saving throws, -2 to its attacks.
 */
void ProtFromEvilEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing &&
        (CurrentPlayer->alignment == AL_LAWFUL_EVIL ||
         CurrentPlayer->alignment == AL_NEUTRAL_EVIL ||
         CurrentPlayer->alignment == AL_CHAOTIC_EVIL)) {
        SaveRollValue += 2;
        HitRollValue -= 2;
    }
}

/*
 * ProtFromGoodEffect   [$2417c]
 * The same against a good attacker.
 */
void ProtFromGoodEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing &&
        (CurrentPlayer->alignment == AL_LAWFUL_GOOD ||
         CurrentPlayer->alignment == AL_NEUTRAL_GOOD ||
         CurrentPlayer->alignment == AL_CHAOTIC_GOOD)) {
        SaveRollValue += 2;
        HitRollValue -= 2;
    }
}

/*
 * ResistColdEffect   [$241ae]
 * Cold does half damage, +3 to the saving throw.
 */
void ResistColdEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (DamageType & DMG_COLD)) {
        DamageAmount /= 2;
        SaveRollValue += 3;
    }
}

/*
 * CharmedEffect   [$241d0]
 * In combat the charmed creature goes over to the charmer's side (once:
 * the old side is kept in the parameter) and becomes computer controlled;
 * on removal it goes back.  While charmed its morale is 100.
 */
void CharmedEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if ((uint8_t)removing) {
        pl->combat_side = (ef->param & CHARM_OLD_SIDE) / CHARM_OLD_SIDE;
        if (pl->control == CONTROL_CHARMED) {
            pl->control = 0;
            pl->auto_control = 0;
        }
    } else {
        if (!(ef->param & CHARM_SIDE_CHANGED)) {
            ef->param = ef->param + (int8_t)pl->combat_side * CHARM_OLD_SIDE + CHARM_SIDE_CHANGED;
            pl->combat_side = ef->param / CHARM_NEW_SIDE;
            pl->auto_control = 1;
            if (!(pl->control & CONTROL_NPC))
                pl->control = CONTROL_CHARMED;
            pl->turn->target = NULL;
            CountCombatSides();
        }
        MoraleValue = 100;
    }
}

/*
 * BarkskinEffect   [$24272]
 * +1 to the saving throws except against spells, -1 to the attacks.
 */
void BarkskinEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        if (!(DamageType & DMG_MAGIC))
            SaveRollValue++;
        HitRollValue--;
    }
}

/*
 * EmptyEffectHandler   [$2428a]
 */
void EmptyEffectHandler(void)
{
}

/*
 * SlowPoisonEffect   [$2428c]
 * When slow poison runs out (the handler is called on removal) it comes
 * back as another effect for 10 more turns, and the poison takes one hit
 * point (not the last one).
 */
void SlowPoisonEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (AddEffectUnlessSuppressed(pl, EF_SLOW_POISON_DAMAGE, ef->param, 10) && pl->hp > 1) {
        DamageType = 0;
        DamagePlayer(pl, 1, 0, 0);
        if (GameMode != GM_COMBAT)
            PrintPartyRow(pl, pl == CurrentPlayer);
    }
}

/*
 * EmptyEffectHandler2   [$242fa]
 */
void EmptyEffectHandler2(void)
{
}

/*
 * ShieldEffect   [$242fc]
 * Armour class at least that of the spell, +1 to the saving throws,
 * magic missiles do nothing.
 */
void ShieldEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing) {
        if (pl->armor_class < AC_SHIELD_SPELL)
            pl->armor_class = AC_SHIELD_SPELL;
        SaveRollValue++;
        if (CastingSpell == SPELL_MAGIC_MISSILE)
            DamageAmount = 0;
    }
}

/*
 * ResistCharmEffect   [$2432e]
 * 30% chance to resist charm and sleep.
 */
void ResistCharmEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && RollDice(1, 100) <= 30) {
        CancelIncomingEffect(EF_CHARMED);
        CancelIncomingEffect(EF_ASLEEP);
    }
}

/*
 * ResistFireEffect   [$2435c]
 * Fire does half damage, +3 to the saving throw.
 */
void ResistFireEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (DamageType & DMG_FIRE)) {
        DamageAmount /= 2;
        SaveRollValue += 3;
    }
}

/*
 * SilencedEffect   [$2437e]
 * In combat a silenced creature cannot cast: the spell it was preparing
 * is lost (marked as cast) and it can no longer cast or use items.
 */
void SilencedEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (pl->turn == NULL)
        return;
    if (!(uint8_t)removing) {
        if (pl->turn->can_use_items)
            PlayerMessage(pl, (uint8_t *)FormatText((int32_t)FmtIsSilenced, EffectNames[EF_SILENCED]), 10, 1);
        if (pl->turn->spell != 0)
            MarkSpellCast(pl, pl->turn->spell);
        pl->turn->spell = 0;
        pl->turn->can_use_items = 0;
        pl->turn->can_cast = 0;
    }
}

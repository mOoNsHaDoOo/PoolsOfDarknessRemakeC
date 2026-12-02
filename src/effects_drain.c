/* effects_drain.c - module m24da8 ($24DA8-$25160) of the original program.
 *
 * Effect handlers (see snakes_effect.c): hit point drain, to-hit
 * penalties against some attackers, prayer, fire shields, ring of
 * invisibility, globe of invulnerability, petrifying gaze.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern int16_t  DamageAmount;      /* $76AD0 damage of the incoming attack or spell */
extern uint16_t DamageType;        /* $76AD2 kind of that damage */
extern int8_t  SaveRollValue;     /* $77902 bonus to the saving throw being rolled */
extern uint8_t SaveSucceeded;     /* $77901 the target made its saving throw */
extern int8_t  HitRollValue;      /* $76952 bonus to the attack roll being made */
extern struct Player *ActionTarget;     /* $77918 target of the current action */
extern uint8_t GameMode;          /* $75B12 GM_* */
extern uint8_t  GameSaved;  /* $75B42 the game has been saved (party menu) */
extern uint8_t  CombatMenuAnswered;  /* $75E29 a target was chosen */
/* chooses the targets of a spell or special attack (see the combat spell
 * code): kind, count, set to non zero when a target was found */
extern void (*ChooseSpellTargetsHook)(int16_t kind, int16_t count, uint8_t *found);

extern __far char MsgGazes[];           /* $25136 */
extern __far char MsgReflectsIt[];      /* $2513F */
extern __far char MsgTurnedToStone[];   /* $2514C */

#define DMG_FIRE         0x01
#define DMG_COLD         0x02

#define CREATURE_BIT2    0x04   /* creature_flags */
#define CREATURE_BIT5    0x20

#define EF_HP_DRAIN_TICK        0x2c    /* the drain comes back as this effect */
#define PRAYER_SIDE             0x80    /* prayer parameter: side of the caster */

/* petrifying gaze */
#define GAZE_TARGET_KIND        0x82
#define MISSILE_GAZE            0x14
#define EF_GAZE_REFLECTABLE     0x3b    /* the gazer's gaze can be reflected */
#define EF_REFLECTS_GAZE        0x48    /* the target reflects gazes */
#define EF_STONE_IMMUNE_A       0x7e    /* the target cannot be petrified */
#define EF_STONE_IMMUNE_B       0x4f
#define SAVE_VS_PETRIFY         1

/* a missile from one creature to another on the combat map */
static void gaze_missile(struct Player *from, struct Player *to)
{
    int8_t to_y, to_x, from_y, from_x;

    to_y = CombatantY(to);
    to_x = CombatantX(to);
    from_y = CombatantY(from);
    from_x = CombatantX(from);
    AnimateMissile(from_x, from_y, to_x, to_y, 4, 0x2d);
}

/*
 * HitPointDrainEffect   [$24da8]
 * Called when a step of the drain runs out: the drain goes on (unless
 * effects are being removed quietly) and takes a hit point; with one
 * hit point left the creature becomes helpless instead.
 */
void HitPointDrainEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!AddEffectUnlessSuppressed(pl, EF_HP_DRAIN_TICK, ef->param, 10))
        return;
    if (pl->hp < 2) {
        AddEffect(pl, EF_HELPLESS, 0, 0xff, 0);
    } else {
        DamageType = 0;
        DamagePlayer(pl, 1, 0, 0);
        if (GameMode != GM_COMBAT)
            PrintPartyRow(pl, pl == CurrentPlayer);
    }
}

/*
 * EffectToHitMinus4FlagBit2   [$24e2e]
 * -4 to hit for an attacker with bit 2 of creature_flags.
 */
void EffectToHitMinus4FlagBit2(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (CurrentPlayer->creature_flags & CREATURE_BIT2))
        HitRollValue -= 4;
}

/*
 * EffectToHitMinus4FlagBit5   [$24e4c]
 * -4 to hit for an attacker with bit 5 of creature_flags.
 */
void EffectToHitMinus4FlagBit5(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (CurrentPlayer->creature_flags & CREATURE_BIT5))
        HitRollValue -= 4;
}

/*
 * PrayerEffect   [$24e6a]
 * Creatures of the caster's side get +1 to hit and to the saving throws,
 * the others -1.
 */
void PrayerEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (pl->combat_side == (uint8_t)((ef->param & PRAYER_SIDE) / PRAYER_SIDE)) {
        AddSaveAndHitBonus(pl, ef, (int8_t)removing);
    } else {
        HitRollValue--;
        SaveRollValue--;
    }
}

/*
 * FireShieldHotEffect   [$24ec4]
 * Hot flames: +2 to the saving throws against cold; fire does double
 * damage when the saving throw failed.
 */
void FireShieldHotEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (DamageType & DMG_COLD)
        SaveRollValue += 2;
    else if (!SaveSucceeded && (DamageType & DMG_FIRE))
        DamageAmount *= 2;
}

/*
 * FireShieldColdEffect   [$24f04]
 * Cold flames: +2 to the saving throws against fire; cold does double
 * damage, unless GameSaved is set (sic: the hot shield tests the saving
 * throw here).
 */
void FireShieldColdEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (DamageType & DMG_FIRE)
        SaveRollValue += 2;
    else if ((DamageType & DMG_COLD) && !GameSaved)
        DamageAmount *= 2;
}

/*
 * EmptyEffectHandler3   [$24f34]
 */
void EmptyEffectHandler3(void)
{
}

/*
 * InvisibilityRingEffect   [$24f36]
 * The ring keeps the wearer invisible (a one-turn invisibility renewed
 * each time); taking it off in combat ends the invisibility.
 */
void InvisibilityRingEffect(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing) {
        if (GameMode == GM_COMBAT)
            RemoveEffect(pl, EF_INVISIBLE_SPELL, NULL);
    } else {
        AddEffect(pl, EF_INVISIBLE_SPELL, 1, 12, 0);
    }
}

/*
 * EffectGlobeOfInvulnerability   [$24f7c]
 * Spells of level 1 to 4 have no effect.
 */
void EffectGlobeOfInvulnerability(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if ((uint8_t)removing)
        return;
    if (CastingSpell != 0 && SpellTable[CastingSpell].spell_level <= 4)
        CancelIncomingEffect(0);
}

/*
 * PetrifyingGaze   [$24fa8]
 * The creature gazes at an opponent it chooses: unless the gaze is
 * reflected back at it, the target turns to stone when it fails its
 * saving throw and is not protected.
 */
void PetrifyingGaze(struct Player *pl, struct Effect *ef, int16_t removing)
{
    struct Effect *found;

    if ((uint8_t)removing)
        return;
    ChooseSpellTargetsHook(GAZE_TARGET_KIND, 1, &CombatMenuAnswered);
    if (IsPartySide(pl) != FirstSpellTarget->combat_side)
        CombatMenuAnswered = 0;
    if (!CombatMenuAnswered)
        return;

    ActionTarget = FirstSpellTarget;
    PlayerMessage(pl, (uint8_t *)MsgGazes, 10, 0);
    LoadMissileFrames(MISSILE_GAZE);
    gaze_missile(pl, ActionTarget);
    if (FindEffect(pl, EF_GAZE_REFLECTABLE, (uint8_t *)&found) &&
        FindEffect(ActionTarget, EF_REFLECTS_GAZE, (uint8_t *)&found)) {
        PlayerMessage(ActionTarget, (uint8_t *)MsgReflectsIt, 12, 0);
        gaze_missile(ActionTarget, pl);
        ActionTarget = pl;
    }
    if (!SavingThrow(ActionTarget, SAVE_VS_PETRIFY, 0) &&
        !FindEffect(ActionTarget, EF_STONE_IMMUNE_A, (uint8_t *)&found) &&
        !FindEffect(ActionTarget, EF_STONE_IMMUNE_B, (uint8_t *)&found))
        KnockOut(ActionTarget, STATUS_PETRIFIED, (int32_t)MsgTurnedToStone);
}

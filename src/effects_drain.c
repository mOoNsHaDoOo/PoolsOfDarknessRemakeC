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

/* PetrifyingGaze chooses its target through ChooseSpellTargetsHook
 * (pod_vars.h): spell, count, and a flag set to non zero when a target
 * was found */

extern __far char MsgGazes[];           /* $25136 */
extern __far char MsgReflectsIt[];      /* $2513F */
extern __far char MsgTurnedToStone[];   /* $2514C */

#define CREATURE_BIT2    0x04   /* creature_flags */
#define CREATURE_BIT5    0x20

#define PRAYER_SIDE             0x80    /* prayer parameter: side of the caster */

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
    if (!AddEffectUnlessSuppressed(pl, EF_HP_DRAIN, ef->param, 10))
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
 * EffectDwarfTrait   [$24e2e]
 * Handler of EF_DWARF_TRAIT (racial): -4 to hit for an attacker with bit 2 of creature_flags.
 */
void EffectDwarfTrait(struct Player *pl, struct Effect *ef, int16_t removing)
{
    if (!(uint8_t)removing && (CurrentPlayer->creature_flags & CREATURE_BIT2))
        HitRollValue -= 4;
}

/*
 * EffectGnomeTrait   [$24e4c]
 * Handler of EF_GNOME_TRAIT (racial): -4 to hit for an attacker with bit 5 of creature_flags.
 */
void EffectGnomeTrait(struct Player *pl, struct Effect *ef, int16_t removing)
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
#ifdef POD_FIX_BUGS
    else if (!SaveSucceeded && (DamageType & DMG_COLD))   /* fix: the saving throw, as the hot
                                                             shield */
        DamageAmount *= 2;
#else
    else if ((DamageType & DMG_COLD) && !GameSaved)
        DamageAmount *= 2;
#endif
}

/*
 * EffectPoisonedNop   [$24f34]
 * Effect handler that does nothing (the one of EF_POISONED).
 */
void EffectPoisonedNop(void)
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
    /* targets as for the wand of paralyzation */
    ChooseSpellTargetsHook(SP_WAND_OF_PARALYZATION, 1, &CombatMenuAnswered);
    if (IsPartySide(pl) != FirstSpellTarget->combat_side)
        CombatMenuAnswered = 0;
    if (!CombatMenuAnswered)
        return;

    ActionTarget = FirstSpellTarget;
    PlayerMessage(pl, MsgGazes, PANEL_MESSAGE_ROW, 0);
    LoadMissileFrames(MISSILE_LIGHTNING);
    gaze_missile(pl, ActionTarget);
    if (FindEffect(pl, EF_GAZE_REFLECTABLE, &found) &&
        FindEffect(ActionTarget, EF_REFLECTS_GAZE, &found)) {
        PlayerMessage(ActionTarget, MsgReflectsIt, 12, 0);
        gaze_missile(ActionTarget, pl);
        ActionTarget = pl;
    }
    if (!SavingThrow(ActionTarget, SAVE_VS_PETRIFY, 0) &&
        !FindEffect(ActionTarget, EF_GAZE_IMMUNE, &found) &&
        !FindEffect(ActionTarget, EF_FIRE_HEALS, &found))
        KnockOut(ActionTarget, STATUS_PETRIFIED, MsgTurnedToStone);
}

/* camp_fix.c - module m11722 ($11722-$12372) of the original program.
 *
 * The fix command in camp: the party heals itself with the spells its clerics,
 * druids and magic-users can memorize.  The time needed is computed first
 * (the player may stop), then hit points are rolled and shared out and the
 * ailments are cured one spell at a time: restoration of drained levels,
 * heal (enfeeblement and blindness), stone to flesh, neutralize poison,
 * raise dead and resurrection, remove curse, cure blindness.
 * Also the alternative camp menu (order, drop, speed, icon, level).
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 * The original has a few slips (a pointer moved instead of the counter it
 * points to); they are kept, and marked, where they change what happens.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char EmptyTitle2[];         /* $117F2 "" */
extern __far char MsgIsHealed[];         /* $122E8 */
extern __far char MsgBackToFlesh[];      /* $122F2 */
extern __far char MsgDetoxified[];       /* $1230B */
extern __far char MsgResurrected[];      /* $12319 */
extern __far char MsgRaisedFromDead[];   /* $1232E */
extern __far char MsgCurseRemoved[];     /* $1234C */
extern __far char MsgRegainsSight[];     /* $12363 */

/* the spell with number n (SpellNames) is known: bit (n-1) % 8 of
 * known_spells[(n-1) / 8] */
#define KNOWS(pl, n)  ((pl)->known_spells[((n) - 1) / 8] & BitMasks[((n) - 1) % 8])

#define CON(pl)  ((pl)->ability[AB_CON].current)

enum { ALT_ORDER, ALT_DROP, ALT_SPEED, ALT_ICON, ALT_LEVEL, ALT_EXIT };

/*
 * AltMenu   [$11722]
 * Party order, drop a member (only with more than one), game speed,
 * combat icon, difficulty level.
 */
void AltMenu(void)
{
    uint8_t choice = 0xff;
    uint8_t highlight;

    MenuSelection = 1;
    while (choice != ALT_EXIT) {
        MenuInitEntries(5);
        choice = WaitContinue(EmptyTitle2, AltMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC) {
                choice = ALT_EXIT;
                MenuSelection = highlight;
            } else {
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
            }
            continue;
        }
        MenuSelection = highlight;
        switch (choice) {
        case ALT_ORDER:
            PartyOrderMenu();
            MenuSelection = highlight;
            break;
        case ALT_DROP:
            if (GameVars->party_count > 1) {
                AskAreYouSure();
                MenuSelection = highlight;
            }
            break;
        case ALT_SPEED:
            GameSpeedMenu();
            MenuSelection = highlight;
            break;
        case ALT_ICON:
            EditCombatIcon();
            RedrawScreen();
            MenuSelection = highlight;
            break;
        case ALT_LEVEL:
            DifficultyMenu();
            MenuSelection = highlight;
            break;
        }
    }
}

/*
 * CountDrainedLevels   [$117f4]
 * Levels the character lost to level drain, all classes together.
 */
int8_t CountDrainedLevels(struct Player *pl)
{
    int8_t cls, lost = 0;

    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] < pl->level_max[cls])
            lost += pl->level_max[cls] - pl->level[cls];
    }
    return lost;
}

/*
 * CountPartyAilments   [$11862]
 * How many members are cursed, blind, mentally enfeebled (counted instead
 * of blind), poisoned and petrified.  The original also meant to count the
 * dead and the drained levels, but adds to the pointers instead of the
 * counters: *dead and *drained always stay 0.
 */
void CountPartyAilments(uint16_t *dead, uint16_t *cursed, uint16_t *blind, uint16_t *enfeebled,
                        uint16_t *poisoned, uint16_t *petrified, uint16_t *drained)
{
    struct Player *pl;
    struct Effect *found;

    *drained = 0;
    *dead = 0;
    *cursed = 0;
    *blind = 0;
    *enfeebled = 0;
    *poisoned = 0;
    *petrified = 0;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
#ifdef POD_FIX_BUGS
        *drained += CountDrainedLevels(pl); /* fix: the drained levels and */
        if (pl->status == STATUS_DEAD)      /* the dead are counted */
            (*dead)++;
#else
        CountDrainedLevels(pl);             /* result lost (see above) */
#endif
        if (pl->status == STATUS_PETRIFIED)
            (*petrified)++;
        if (FindEffect(pl, EF_ACCURSED, &found))
            (*cursed)++;
        if (FindEffect(pl, EF_POISONED, &found))
            (*poisoned)++;
        if (FindEffect(pl, EF_MENTALLY_ENFEEBLED, &found))
            (*enfeebled)++;
        else if (FindEffect(pl, EF_BLIND, &found))
            (*blind)++;
    }
}

/*
 * IsPlayerOkay   [$11950]
 * True when the character's status is okay (not unconscious, dead, ...).
 */
int8_t IsPlayerOkay(struct Player *pl)
{
    return (int8_t)(pl->status == STATUS_OKAY);
}

/*
 * CountHealingSpells   [$11970]
 * For every member in good shape: the hit points the cure spells he knows
 * can heal at most (adds to *hit_points: 9 per cure light wounds, 17 per
 * cure serious, 27 per cure critical, 50 per heal) and how many of the
 * other healing spells he can memorize.
 */
void CountHealingSpells(uint16_t *hit_points, uint16_t *resurrection, uint16_t *cure_blindness,
                        uint16_t *stone_to_flesh, uint16_t *remove_curse, uint16_t *raise_dead,
                        uint16_t *neutralize_poison, uint16_t *heal)
{
    struct Player *pl;
    uint16_t hp = 0;
    uint8_t *slots;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (!IsPlayerOkay(pl))
            continue;
        slots = pl->spells_per_level;
        if (KNOWS(pl, SP_CURE_LIGHT_WOUNDS))
            hp += slots[SLOTS(SPELLS_CLERIC, 1)] * 9;
        if (KNOWS(pl, SP_CURE_SERIOUS_WOUNDS))
            hp += slots[SLOTS(SPELLS_CLERIC, 4)] * 17;
        if (KNOWS(pl, SP_CURE_CRITICAL_WOUNDS))
            hp += slots[SLOTS(SPELLS_CLERIC, 5)] * 27;
        if (KNOWS(pl, SP_HEAL)) {
            hp += slots[SLOTS(SPELLS_CLERIC, 6)] * 50;
            *heal += slots[SLOTS(SPELLS_CLERIC, 6)];
        }
        if (KNOWS(pl, SP_NEUTRALIZE_POISON))
            *neutralize_poison += slots[SLOTS(SPELLS_CLERIC, 4)];
        if (KNOWS(pl, SP_RAISE_DEAD))
            *raise_dead += slots[SLOTS(SPELLS_CLERIC, 5)];
        if (KNOWS(pl, SP_REMOVE_CURSE))
            *remove_curse += slots[SLOTS(SPELLS_CLERIC, 3)];
        if (KNOWS(pl, SP_REMOVE_CURSE_MAGE))
            *remove_curse += slots[SLOTS(SPELLS_MAGE, 3)];
        if (KNOWS(pl, SP_STONE_TO_FLESH))
            *stone_to_flesh += slots[SLOTS(SPELLS_MAGE, 6)];
        if (KNOWS(pl, SP_CURE_BLINDNESS))
            *cure_blindness += slots[SLOTS(SPELLS_CLERIC, 3)];
        if (KNOWS(pl, SP_RESURRECTION))
            *resurrection += slots[SLOTS(SPELLS_CLERIC, 6)];
    }
    *hit_points += hp;
}

/*
 * RollCampHealing   [$11ae4]
 * Rolls the hit points the cure spells give: 1d8, 2d8+1, 3d8+3 and 4d8+3
 * for the four counts.
 */
void RollCampHealing(uint16_t *hit_points, uint16_t *cure4, uint16_t *cure3, uint16_t *cure2,
                     uint16_t *cure1)
{
    uint16_t hp = 0;
    uint8_t i;

    for (i = 1; i <= *cure1; i++)
        hp += RollDice(1, 8);
    for (i = 1; i <= *cure2; i++)
        hp += RollDice(2, 8) + 1;
    for (i = 1; i <= *cure3; i++)
        hp += RollDice(3, 8) + 3;
    for (i = 1; i <= *cure4; i++)
        hp += RollDice(4, 8) + 3;
    *hit_points += hp;
}

/*
 * PartyHitPointsLost   [$11b8a]
 * Total hit points the party is missing (maximum minus current, summed
 * over all members).
 */
int16_t PartyHitPointsLost(void)
{
    struct Player *pl;
    int16_t lost = 0;

    for (pl = PartyList; pl != NULL; pl = pl->next)
        lost += (uint16_t)pl->hp_max - (uint16_t)pl->hp;
    return lost;
}

/*
 * ComputeHealTime   [$11bb6]
 * Counts the cure spells of the members in good shape with some wisdom
 * and sets the rest time of the camp menu to the longest time a member
 * needs to memorize his (15, 30, 60, 75, 90 minutes per spell); if the
 * spells can heal more than the party lost, the time is divided by
 * their ratio, in whole numbers (CampFixParty calls it only when some
 * hit points are lost, so the ratio never divides by zero).  A member not in good shape repeats the
 * time of the member before him (the original keeps the values).
 */
void ComputeHealTime(uint16_t *cure4, uint16_t *cure3, uint16_t *cure2, uint16_t *cure1,
                     uint16_t *hit_points)
{
    struct Player *pl;
    uint16_t t_light = 0, t_druid = 0, t_serious = 0, t_critical = 0, t_heal = 0;
    uint16_t longest = 0, member_time;
    uint8_t n;

    *cure1 = 0;
    *cure2 = 0;
    *cure3 = 0;
    *cure4 = 0;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
#ifdef POD_FIX_BUGS
        /* fix: a member not in good shape needs no time */
        t_light = t_druid = t_serious = t_critical = t_heal = 0;
#endif
        if (IsPlayerOkay(pl) && pl->ability[AB_WIS].current > 3) {
            n = pl->spells_per_level[SLOTS(SPELLS_CLERIC, 1)];
            *cure1 += n;
            t_light = n * 15;
            n = pl->spells_per_level[SLOTS(SPELLS_DRUID, 2)];
            *cure1 += n;
            t_druid = n * 30;
            *cure2 += pl->spells_per_level[SLOTS(SPELLS_CLERIC, 4)];
            t_serious = pl->spells_per_level[SLOTS(SPELLS_CLERIC, 4)] * 60;
            *cure3 += pl->spells_per_level[SLOTS(SPELLS_CLERIC, 5)];
            t_critical = pl->spells_per_level[SLOTS(SPELLS_CLERIC, 5)] * 75;
            *cure4 += pl->spells_per_level[SLOTS(SPELLS_CLERIC, 6)];
            t_heal = pl->spells_per_level[SLOTS(SPELLS_CLERIC, 6)] * 90;
        }
        member_time = t_light + t_druid + t_serious + t_critical + t_heal;
        if (longest < member_time)
            longest = member_time;
    }
    if ((uint16_t)PartyHitPointsLost() < *hit_points)
        longest /= (uint16_t)(*hit_points / (uint16_t)PartyHitPointsLost());

    RestHours = longest / 60;
    RestTensOfMinutes = (uint16_t)(longest - RestHours * 60) / 10;
    RestMinutes = longest % 10;
}

/*
 * ComputeCureTime   [$11d14]
 * Counts the curing spells the party can memorize and sets the rest time
 * to what curing the ailments needs: per cure 105 minutes (restoration,
 * resurrection), 90 (heal, stone to flesh), 75 (raise dead, only without
 * resurrection), 60 (neutralize poison), 45 (cure blindness, remove curse).
 * The magic-user's remove curse is counted with the level 4 slots here,
 * with the level 3 slots in CountHealingSpells.
 */
void ComputeCureTime(uint16_t *cursed, uint16_t *blind, uint16_t *poisoned, uint16_t *petrified,
                     uint16_t *enfeebled, uint16_t *dead, uint16_t *drained,
                     uint16_t *cure_blindness, uint16_t *remove_curse, uint16_t *neutralize_poison,
                     uint16_t *raise_dead, uint16_t *stone_to_flesh, uint16_t *heal,
                     uint16_t *resurrection, uint16_t *restoration)
{
    struct Player *pl;
    uint8_t *slots;
    uint16_t minutes;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (!IsPlayerOkay(pl))
            continue;
        slots = pl->spells_per_level;
        *restoration += slots[SLOTS(SPELLS_CLERIC, 7)];
        *resurrection += slots[SLOTS(SPELLS_CLERIC, 7)];
        *heal += slots[SLOTS(SPELLS_CLERIC, 6)];
        *stone_to_flesh += slots[SLOTS(SPELLS_MAGE, 6)];
        *raise_dead += slots[SLOTS(SPELLS_CLERIC, 5)];
        *neutralize_poison += slots[SLOTS(SPELLS_CLERIC, 4)];
        *remove_curse += slots[SLOTS(SPELLS_MAGE, 4)];
        *remove_curse += slots[SLOTS(SPELLS_CLERIC, 3)];
        *cure_blindness += slots[SLOTS(SPELLS_CLERIC, 3)];
    }
    /* one call after the other, in the original order */
    minutes  = (uint16_t)MinUnsignedWord(*restoration, *drained) * 105;
    minutes += (uint16_t)MinUnsignedWord(*resurrection, *dead) * 105;
    minutes += (uint16_t)MinUnsignedWord(*heal, *enfeebled) * 90;
    minutes += (uint16_t)MinUnsignedWord(*stone_to_flesh, *petrified) * 90;
    if (*resurrection == 0) {
        minutes += (uint16_t)MinUnsignedWord(*raise_dead, *dead) * 75;
        *raise_dead = 0;
    }
    minutes += (uint16_t)MinUnsignedWord(*neutralize_poison, *poisoned) * 60;
    minutes += (uint16_t)MinUnsignedWord(*cure_blindness, *blind) * 45;
    minutes += (uint16_t)MinUnsignedWord(*remove_curse, *cursed) * 45;

    RestHours = minutes / 60;
    RestTensOfMinutes = (minutes % 60) / 10;
    RestMinutes = minutes % 10;
}

/*
 * DistributeHealing   [$11ed2]
 * Shares the rolled hit points out among the wounded, in party order.
 */
void DistributeHealing(uint16_t *hit_points)
{
    struct Player *pl;
    uint16_t need;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (pl->hp >= pl->hp_max)
            continue;
        need = (uint16_t)pl->hp_max - (uint16_t)pl->hp;
        if (need > *hit_points)
            need = *hit_points;
        if (need != 0 && HealPlayer(pl, need, 0) && need <= *hit_points)
            *hit_points -= need;
    }
}

/* raise dead: the character loses a point of constitution; above 13 the
 * maximum hit points then lose (hp_max - hp_base) divided by the
 * constitution bonus of all his levels added up (not the bonus itself),
 * except for a character of constitution 17 or more who is neither
 * fighter nor paladin (nor a former fighter, by dual_class_level) */
static void lose_constitution_hit_points(struct Player *pl, uint16_t *raise_dead)
{
    uint8_t bonus_hp, per_level;
    int8_t cls;

    if (CON(pl) != 0 && *raise_dead != 0)
        CON(pl)--;
    bonus_hp = (pl->hp_max > pl->hp_base) ? pl->hp_max - pl->hp_base : 0;
    if (CON(pl) <= 13)
        return;
    per_level = 0;
    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] == 0)
            continue;
        if (cls == CL_FIGHTER || cls == CL_PALADIN || cls == CL_RANGER || cls == CL_KNIGHT)
            per_level += (CON(pl) - 14) * pl->level[cls];
        else if (CON(pl) < 16)
            per_level += pl->level[cls];
        else
            per_level += pl->level[cls] * 2;
    }
    if (per_level != 0)
        bonus_hp = (uint8_t)((uint32_t)bonus_hp / (uint32_t)per_level);
    if (CON(pl) < 17 || pl->level[CL_FIGHTER] != 0 || pl->level[CL_PALADIN] != 0 ||
        pl->dual_class_level < pl->level[CL_FIGHTER])
        pl->hp_max -= bonus_hp;
}

/*
 * CampFix   [$11f2e]
 * Cures every member with the spells counted (each counter goes down by
 * one per spell used).  Restoration: the original moves the pointer to the
 * counter instead of the counter, so after one restoration it reads the
 * word before it (in CampFixParty's frame); cure blindness heals the
 * current player instead of the member and is not counted (the same in
 * Death Knights of Krynn, which counts its other cures correctly).
 */
void CampFix(uint16_t *cure_blindness, uint16_t *remove_curse, uint16_t *raise_dead,
             uint16_t *neutralize_poison, uint16_t *stone_to_flesh, uint16_t *heal,
             uint16_t *restoration, uint16_t *resurrection)
{
    struct Player *pl;
    struct Effect *found;
    int8_t healed;

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        healed = 0;
        while (CountDrainedLevels(pl) != 0 && *restoration != 0) {
            FirstSpellTarget = pl;
            CastingSpell = SP_RESTORATION;
            SpellHandlers[SP_RESTORATION]();
#ifdef POD_FIX_BUGS
            (*restoration)--;                   /* fix: the counter */
#else
            restoration--;                      /* sic: the pointer */
#endif
        }
        if (*heal != 0 && FindEffect(pl, EF_MENTALLY_ENFEEBLED, &found)) {
            RemoveEffect(pl, EF_MENTALLY_ENFEEBLED, NULL);
            if (FindEffect(pl, EF_BLIND, &found))
                RemoveEffect(pl, EF_BLIND, NULL);
            healed = 1;
            PlayerMessage(pl, MsgIsHealed, PANEL_MESSAGE_ROW, 1);
            (*heal)--;
            RecomputeStat(pl, 1);
            RecomputeStat(pl, 2);
        }
        if (*stone_to_flesh != 0 && pl->status == STATUS_PETRIFIED) {
            pl->status = STATUS_OKAY;
            pl->active = 1;
            pl->hp = 1;
            PlayerMessage(pl, MsgBackToFlesh, PANEL_MESSAGE_ROW, 1);
            (*stone_to_flesh)--;
        }
        if (*neutralize_poison != 0 && FindEffect(pl, EF_POISONED, &found)) {
            if (pl->hp == 0)
                pl->hp = 1;
            EffectAddSuppressed = 1;
            RemoveEffect(pl, EF_POISONED, NULL);
            RemoveEffect(pl, EF_POISON_DAMAGE, NULL);
            RemoveEffect(pl, EF_SLOW_POISON, NULL);
            EffectAddSuppressed = 0;
            pl->active = 1;
            pl->status = STATUS_OKAY;
            PlayerMessage(pl, MsgDetoxified, PANEL_MESSAGE_ROW, 1);
            (*neutralize_poison)--;
        }
        if ((*raise_dead != 0 || *resurrection != 0) && pl->status == STATUS_DEAD &&
            pl->race != RACE_ELF) {
            EffectAddSuppressed = 1;
            RemoveEffect(pl, EF_POISONED, NULL);
            EffectAddSuppressed = 0;
            pl->hp = 1;
            pl->status = STATUS_OKAY;
            pl->active = 1;
            if (*resurrection == 0) {
                lose_constitution_hit_points(pl, raise_dead);
                PlayerMessage(pl, MsgRaisedFromDead, PANEL_MESSAGE_ROW, 1);
                (*raise_dead)--;
            } else {
                *raise_dead = 0;
                PlayerMessage(pl, MsgResurrected, PANEL_MESSAGE_ROW, 1);
                (*resurrection)--;
            }
        }
        if (*remove_curse != 0 && FindEffect(pl, EF_ACCURSED, &found)) {
            FirstSpellTarget = pl;
            RemoveCurse();
            PlayerMessage(pl, MsgCurseRemoved, PANEL_MESSAGE_ROW, 1);
            (*remove_curse)--;
        }
        if (!healed && *cure_blindness != 0 && FindEffect(pl, EF_BLIND, &found)) {
#ifdef POD_FIX_BUGS
            /* fix: the member is cured, and the spell is counted */
            RemoveEffect(pl, EF_BLIND, NULL);
            PlayerMessage(pl, MsgRegainsSight, PANEL_MESSAGE_ROW, 1);
            (*cure_blindness)--;
#else
            RemoveEffect(CurrentPlayer, EF_BLIND, NULL);     /* sic: CurrentPlayer */
            PlayerMessage(CurrentPlayer, MsgRegainsSight, PANEL_MESSAGE_ROW, 1);
#endif
        }
    }
}

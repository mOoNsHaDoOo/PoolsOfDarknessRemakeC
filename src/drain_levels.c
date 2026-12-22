/* drain_levels.c - module m25c98 ($25C98-$26128) of the original program.
 *
 * Level drain (undead touch, energy drain): each level lost takes the
 * class with the highest level, halves the way to it in experience,
 * lowers the hit points and the abilities of the class and forgets the
 * memorized spells the character can no longer hold.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_vars.h"
#include "pod_game.h"

/* ExperienceForLevel (another module) is called through this type, so
 * that the call does not depend on how its prototype is written */
typedef int32_t (*XpForLevelFn)(struct Player *pl, int16_t level, int16_t cls);
#define XP_FOR_LEVEL(pl, lvl, cls)  (((XpForLevelFn)ExperienceForLevel)((pl), (lvl), (cls)))

extern __far char MsgGetsDrained[];             /* $260EE */
extern __far char MsgDiesFromDraining[];        /* $260FB */
extern __far char MsgCollapsesFromDraining[];   /* $2610F */


/*
 * TrimMemorizedSpells   [$25c98]
 * Counts the memorized spells per class and level against what the
 * character can memorize now and forgets those beyond: first the
 * memorized ones (a magic-user may keep ExtraMageSpells more), then the
 * ones still selected.  (The counters are cleared with ClearMem.)
 */
void TrimMemorizedSpells(struct Player *pl)
{
    int16_t counts[27];            /* spells kept, [class * 9 + level - 1] */
    uint8_t i;
    uint8_t spell;
    int8_t cls;
    uint8_t lvl;

    ClearMem(counts, sizeof(counts));

    for (i = 0; i <= MEMORIZED_SIZE - 1; i++) {
        if (pl->memorized[i] == 0 || (pl->memorized[i] & SPELL_SELECTED))
            continue;
        spell = pl->memorized[i] & SPELL_ID_MASK;
        cls = SpellTable[spell].spell_class;
        lvl = SpellTable[spell].spell_level;
        if (counts[SLOTS(cls, lvl)] < pl->spells_per_level[SLOTS(cls, lvl)])
            counts[SLOTS(cls, lvl)]++;
        else if (pl->spells_per_level[SLOTS(cls, lvl)] == 0 || !ExtraMageSpells ||
                 cls != SPELLS_MAGE)
            pl->memorized[i] = 0;
        else
            ExtraMageSpells--;
    }

    for (i = 0; i <= MEMORIZED_SIZE - 1; i++) {
        if (!(pl->memorized[i] & SPELL_SELECTED))
            continue;
        spell = pl->memorized[i] & SPELL_ID_MASK;
        cls = SpellTable[spell].spell_class;
        lvl = SpellTable[spell].spell_level;
        if (counts[SLOTS(cls, lvl)] < pl->spells_per_level[SLOTS(cls, lvl)])
            counts[SLOTS(cls, lvl)]++;
        else
            pl->memorized[i] = 0;
    }
}

/*
 * DrainLevels   [$25e8c]
 * The character loses the given number of levels.  The class drained is
 * the one with the highest level (on a tie the one that needs less
 * experience for that level: sic, Death Knights of Krynn drains the one
 * that needs more); the highest values reached are kept in level_max,
 * experience_max, hp_max_prev for a later restoration.  A character left
 * without levels or hit points is gone; one left without current hit
 * points falls unconscious.
 * A character without any level: the original never sets the class and
 * uses what its register D2 holds (the caller's value, read here with
 * getreg); later levels reuse the class of the previous one.
 */
void DrainLevels(struct Player *pl, int16_t levels)
{
    int8_t drained = (int8_t)__builtin_getreg(REG_D2);  /* class drained, see above */
    uint8_t n;
    uint8_t classes;              /* classes the character has or had */
    uint8_t any_level;
    uint8_t highest, lvl;
    int8_t cls;
    int32_t xp_low, xp_high, xp_drained;

    if (pl == NULL)
        return;
    PlayerMessage(pl, MsgGetsDrained, PANEL_MESSAGE_ROW, 0);
    WaitShort();

    for (n = 1; n <= (uint8_t)levels; n++) {
        classes = 0;
        highest = 0;
        for (cls = 0; cls < CLASS_COUNT; cls++) {
            lvl = pl->level[cls];
            if (lvl > 0 || pl->level_max[cls] > 0)
                classes++;
            if (lvl > highest) {
                highest = lvl;
                drained = cls;
            } else if (lvl == highest && highest != 0) {
                xp_drained = XP_FOR_LEVEL(pl, lvl, drained);
#ifdef POD_FIX_BUGS
                /* fix: the class that needs more experience, as in Death
                 * Knights of Krynn */
                if (XP_FOR_LEVEL(pl, highest, cls) > xp_drained) {
#else
                if (xp_drained > XP_FOR_LEVEL(pl, highest, cls)) {  /* sic */
#endif
                    highest = lvl;
                    drained = cls;
                }
            }
        }
#ifdef POD_FIX_BUGS
        /* fix: no level left to drain: stop here (the character is gone
         * below) instead of draining the class in the caller's register */
        if (highest == 0)
            break;
#endif

        if (pl->level_max[drained] <= pl->level[drained])
            pl->level_max[drained] = pl->level[drained];
        if ((int32_t)pl->experience_max <= (int32_t)pl->experience)
            pl->experience_max = pl->experience;
        if (pl->hp_max_prev <= pl->hp_max)
            pl->hp_max_prev = pl->hp_max;

        /* experience halfway between the level below and this one */
        switch (highest) {
        case 1:
            xp_low = 0;
            xp_high = 0;
            break;
        case 2:
            xp_low = 0;
            xp_high = XpTable[drained].for_level[highest];
            break;
        default:
            xp_low = XP_FOR_LEVEL(pl, highest - 1, drained);
            xp_high = XP_FOR_LEVEL(pl, highest, drained);
            break;
        }
        /* (in 32 bits: Death Knights of Krynn kept only the low word) */
        pl->experience = xp_low + (xp_high - xp_low) / 2;

        if (pl->level[drained] > 0)
            pl->level[drained]--;
        if (pl->level[drained] >= pl->dual_class_level)
            AdjustLevelHitPoints(pl, ClassMasks[drained], classes, 0);
        UpdateClassAbilities(pl);
        TrimMemorizedSpells(pl);
    }

    any_level = 0;
    for (cls = 0; cls < CLASS_COUNT; cls++) {
        if (pl->level[cls] > 0)
            any_level = 1;
    }
    if (!any_level || pl->hp_max == 0)
        KnockOut(pl, STATUS_GONE, MsgDiesFromDraining);
    else if (pl->hp == 0)
        KnockOut(pl, STATUS_UNCONSCIOUS, MsgCollapsesFromDraining);
}

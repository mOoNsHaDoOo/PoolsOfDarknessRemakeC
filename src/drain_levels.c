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
#include "pod_vars.h"
#include "pod_game.h"

extern struct ClassExperience XpTable[];   /* $7132C one per class */
extern uint8_t ClassMasks[];      /* $71E81 bit of each class (CL_*) */

/* the builtin of SAS/C that reads a register (dos.h: getreg) */
extern long __builtin_getreg(int);
#define REG_D2  2

/* ExperienceForLevel (another module) is called through this type, so
 * that the call does not depend on how its prototype is written */
typedef int32_t (*XpForLevelFn)(struct Player *pl, int16_t level, int16_t cls);
#define XP_FOR_LEVEL(pl, lvl, cls)  (((XpForLevelFn)ExperienceForLevel)((pl), (lvl), (cls)))

extern __far char MsgGetsDrained[];             /* $260EE */
extern __far char MsgDiesFromDraining[];        /* $260FB */
extern __far char MsgCollapsesFromDraining[];   /* $2610F */

#define MEMORIZED_SIZE   0x8d   /* entries in Player.memorized */
#define SPELL_SELECTED   0x80   /* selected, not memorized yet */
#define SPELL_ID_MASK    0x7f
#define CLASS_COUNT      7
#define STATUS_GONE      8      /* Player.status: drained away */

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

    ClearMem((int32_t)counts, sizeof(counts));

    for (i = 0; i <= MEMORIZED_SIZE - 1; i++) {
        if (pl->memorized[i] == 0 || (pl->memorized[i] & SPELL_SELECTED))
            continue;
        spell = pl->memorized[i] & SPELL_ID_MASK;
        cls = SpellTable[spell].spell_class;
        lvl = SpellTable[spell].spell_level;
        if (counts[cls * 9 + lvl - 1] < pl->spells_per_level[cls * 9 + lvl - 1])
            counts[cls * 9 + lvl - 1]++;
        else if (pl->spells_per_level[cls * 9 + lvl - 1] == 0 || !ExtraMageSpells ||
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
        if (counts[cls * 9 + lvl - 1] < pl->spells_per_level[cls * 9 + lvl - 1])
            counts[cls * 9 + lvl - 1]++;
        else
            pl->memorized[i] = 0;
    }
}

/*
 * DrainLevels   [$25e8c]
 * The character loses the given number of levels.  The class drained is
 * the one with the highest level (on a tie the one needing more
 * experience); the highest values reached are kept in level_max,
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
    int32_t xp_low, xp_high, xp_a;

    if (pl == NULL)
        return;
    PlayerMessage(pl, (uint8_t *)MsgGetsDrained, 10, 0);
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
                xp_a = XP_FOR_LEVEL(pl, lvl, drained);
                if (xp_a > XP_FOR_LEVEL(pl, highest, cls)) {
                    highest = lvl;
                    drained = cls;
                }
            }
        }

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
        KnockOut(pl, STATUS_GONE, (int32_t)MsgDiesFromDraining);
    else if (pl->hp == 0)
        KnockOut(pl, STATUS_UNCONSCIOUS, (int32_t)MsgCollapsesFromDraining);
}

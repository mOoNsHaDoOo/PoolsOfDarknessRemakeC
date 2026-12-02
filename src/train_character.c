/* train_character.c - module m4ceea ($4CEEA-$4D9B6) of the original program.
 *
 * Classes and levels of a character, the experience each level needs, and
 * training at the training hall: every class with enough experience gains
 * a level (racial level limits apply), the experience beyond the next
 * level is cut back, a magic-user who reaches a new level learns a spell.
 *
 * Hand-written from the original machine code; each function is checked
 * against the original by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

/* Player.race (names: DATA $7320A) */
#define RACE_ELF         0
#define RACE_HALF_ELF    1
#define RACE_DWARF       2
#define RACE_GNOME       3
#define RACE_HALFLING    4
#define RACE_HUMAN       5

#define NUM_CLASSES      7     /* Player.level[], CL_* */
#define NO_CLASS         0x11  /* HumanFormerClass / HumanCurrentClass: none */
#define MAX_TABLE_LEVEL  12    /* levels 0..11 are in the experience table */
#define MAX_LEVEL        40    /* no class trains beyond level 40 */

/* effects given back by the former class of a dual-class human */
#define EF_RANGER_FORMER   0x69
#define EF_PALADIN_FORMER  0x08

#define FOREVER          0xff  /* AddEffect duration */

/* experience needed for each level 0..11, per class */
extern int32_t XpTable[][MAX_TABLE_LEVEL];        /* $7132C */
/* experience for each level beyond 11, per class */
extern int32_t ExperiencePerHighLevel[];                         /* $70F34 */

extern uint8_t ClassMasks[];          /* $71E81 bit of each class (CL_*) */
extern char *ClassNames[];           /* $731C2 class names */
extern uint8_t FreeTraining;          /* $76E8B cheat: train without experience */
extern uint8_t TrainingRefused;             /* $76E8A set when a character could not train */

/* messages of the original program (code hunk) */
extern __far char MsgOnlyConscious[];       /* $4D924 */
extern __far char MsgNotEnoughExperience[]; /* $4D943 */
extern __far char MsgWillBecome[];          /* $4D959 */
extern __far char FmtFirstNewLevel[];       /* $4D967 */
extern __far char FmtNextNewLevel[];        /* $4D979 */
extern __far char MsgWishToTrain[];         /* $4D98B */
extern __far char MsgCongratulations[];     /* $4D9A2 */

/*
 * HumanFormerClass   [$4ceea]
 * The first class with levels among the former levels of a human
 * (classes 0..5), or NO_CLASS; non-humans have none.
 */
int8_t HumanFormerClass(struct Player *pl)
{
    int8_t cls;

    if (pl->race != RACE_HUMAN)
        return NO_CLASS;
    for (cls = 0; cls < 6 && pl->level_former[cls] == 0; cls++)
        ;
    return (int8_t)(pl->level_former[cls] != 0 ? cls : NO_CLASS);
}

/*
 * HumanCurrentClass   [$4cf3a]
 * The first class with levels of a human (classes 0..5), or NO_CLASS.
 */
int8_t HumanCurrentClass(struct Player *pl)
{
    int8_t cls;

    if (pl->race != RACE_HUMAN)
        return NO_CLASS;
    for (cls = 0; cls < 6 && pl->level[cls] == 0; cls++)
        ;
    return (int8_t)(pl->level[cls] != 0 ? cls : NO_CLASS);
}

/*
 * DualClassLevel   [$4cf8a]
 * Level of the current class of a human (0 for the other races).
 */
int8_t DualClassLevel(struct Player *pl)
{
    int8_t cls;

    if (pl->race != RACE_HUMAN)
        return 0;
    for (cls = 0; cls < 6 && pl->level[cls] == 0; cls++)
        ;
    return (int8_t)pl->level[cls];
}

/*
 * IsHuman   [$4cfd6]
 */
int8_t IsHuman(struct Player *pl)
{
    return (int8_t)(pl->race == RACE_HUMAN);
}

/*
 * FormerClassActive   [$4cff8]
 * A dual-class human uses his former class again once the new class has
 * gone beyond its level.
 */
int8_t FormerClassActive(struct Player *pl)
{
    int8_t level = DualClassLevel(pl);

    return (int8_t)((int8_t)pl->dual_class_level < level);
}

/*
 * ClassLevel   [$4d01e]
 * Level of the character in a class: the current one, or the former one
 * of a dual-class human when it is higher and works again.
 */
int16_t ClassLevel(struct Player *pl, int16_t cls)
{
    uint8_t level = pl->level[(int8_t)cls];
    uint8_t former;

    if (FormerClassActive(pl))
        former = pl->level_former[(int8_t)cls];
    else
        former = 0;
    if (former < level)
        former = level;
    return former;
}

/*
 * ExperienceForLevel   [$4d068]
 * Experience needed to reach a level in a class: from the table up to
 * level 11, then a fixed amount per level; $7FFFFFFF (never) from level
 * 41.  The character is not used.
 */
int32_t ExperienceForLevel(struct Player *pl, int16_t level, int16_t cls)
{
    uint8_t lvl = (uint8_t)level;
    int8_t c = (int8_t)cls;
    int32_t needed = 0x7fffffff;

    if (lvl <= MAX_LEVEL) {
        if (lvl < MAX_TABLE_LEVEL)
            needed = XpTable[c][lvl];
        else
            needed = XpTable[c][MAX_TABLE_LEVEL - 1]
                   + (int32_t)(int16_t)(lvl - (MAX_TABLE_LEVEL - 1)) * ExperiencePerHighLevel[c];
    }
    return needed;
}

/* the race of the character keeps it from going beyond 'level' in class
 * 'cls'; some limits are one or two levels lower with a strength or
 * intelligence below 17 (or 18) */
static int8_t at_race_limit(struct Player *pl, int8_t cls, uint8_t level)
{
    uint8_t str = pl->ability[AB_STR].current;
    uint8_t intel = pl->ability[AB_INT].current;
    int8_t limit = 0;

    switch ((int8_t)pl->race) {
    case RACE_ELF:
        if (cls == CL_FIGHTER
            && (level == 7 || (level == 6 && str == 17) || (level == 5 && str < 17)))
            limit = 1;
        if (cls == CL_MAGE
            && (level == 11 || (level == 9 && intel < 17) || (level == 10 && intel == 17)))
            limit = 1;
        break;
    case RACE_HALF_ELF:
        if (cls == CL_CLERIC && level == 5) {
            limit = 1;
        } else {
            if ((cls == CL_FIGHTER || cls == CL_RANGER)
                && (level == 8 || (level == 7 && str == 17) || (level == 6 && str < 17)))
                limit = 1;
            if (cls == CL_MAGE
                && (level == 8 || (level == 7 && intel == 17) || (level == 6 && intel < 17)))
                limit = 1;
        }
        break;
    case RACE_DWARF:
        if (cls == CL_FIGHTER
            && (level == 9 || (level == 8 && str == 17) || (level == 7 && str < 17)))
            limit = 1;
        break;
    case RACE_GNOME:
        if (cls == CL_FIGHTER && (level == 6 || (level == 5 && str < 18)))
            limit = 1;
        if (cls == CL_CLERIC && level >= 7)
            limit = 1;
        break;
    case RACE_HALFLING:
        if (cls == CL_FIGHTER
            && (level == 6 || (level == 5 && str == 17) || (level == 4 && str < 17)))
            limit = 1;
        break;
    }
    return limit;
}

/*
 * TrainCharacter   [$4d0de]
 * Training of the selected character.  Every class that has the
 * experience for its next level (all of them with FreeTraining) gains a
 * level, and so does the class whose next level costs most; experience
 * beyond the level after that is lost (cut to one point below it).  Then
 * shows what the character will become, asks for confirmation, raises the
 * levels, lets a magic-user (or a high ranger) learn a new spell and gives
 * back the abilities of a former class.  While a character is being
 * created only the levels are raised.
 */
void TrainCharacter(void)
{
    int8_t cls, other, best_cls;
    uint8_t level;            /* level of the class being looked at */
    uint8_t train_mask = 0;   /* ClassMasks of the classes that will train */
    uint8_t all_mask = 0;     /* classes with levels (computed, never used) */
    int8_t blocked;
    int32_t next, highest, exp_cap = 0, best;
    uint8_t row, class_count, old_mage_level;
    uint16_t spell_cursor;
    uint8_t more_spells;
    uint8_t spell;
    uint8_t found[4];
    char *text;

    if (CurrentPlayer->status != STATUS_OKAY) {
        ShowMessageLine((int32_t)MsgOnlyConscious, 4, 0);
        return;
    }

    level = 0;
    for (cls = 0; cls < NUM_CLASSES; cls++) {
        if (CurrentPlayer->level[cls] == 0)
            continue;
        all_mask += ClassMasks[cls];
        level = CurrentPlayer->level[cls];
        blocked = at_race_limit(CurrentPlayer, cls, level);
        if (level >= MAX_LEVEL)
            blocked = 1;
        if ((blocked
             || ExperienceForLevel(CurrentPlayer, level + 1, cls)
                > (int32_t)CurrentPlayer->experience)
            && !FreeTraining)
            continue;
        train_mask += ClassMasks[cls];
        /* the experience may not go beyond the level after the next one,
         * of this class or of the class needing most */
        highest = ExperienceForLevel(CurrentPlayer, level + 2, cls);
        for (other = 0; other < NUM_CLASSES; other++) {
            if (CurrentPlayer->level[other] != 0
                && ExperienceForLevel(CurrentPlayer, CurrentPlayer->level[other] + 1, other)
                   > highest)
                highest = ExperienceForLevel(CurrentPlayer, CurrentPlayer->level[other] + 1, other);
        }
        if ((int32_t)CurrentPlayer->experience >= highest && highest > exp_cap)
            exp_cap = highest - 1;
    }

    if (!IsModifyingNewCharacter()) {
        /* among the training classes, the one whose next level needs most
         * experience; 'level' is still the level of the last class of the
         * loop above, not of each class (sic) */
        best = 0;
        for (cls = 0; cls < NUM_CLASSES; cls++) {
            if ((train_mask & ClassMasks[cls])
                && ExperienceForLevel(CurrentPlayer, level + 1, cls) > best) {
                best = ExperienceForLevel(CurrentPlayer, level + 1, cls);
                best_cls = cls;
            }
        }
        if (best > 0) {
            train_mask |= ClassMasks[best_cls];
            next = ExperienceForLevel(CurrentPlayer, level + 2, best_cls);
            if (next > 0 && (int32_t)CurrentPlayer->experience >= next && next > exp_cap)
                exp_cap = next - 1;
        }
    }
    if (!IsModifyingNewCharacter()) {
        /* the same with the level of each class */
        best = 0;
        for (cls = 0; cls < NUM_CLASSES; cls++) {
            level = CurrentPlayer->level[cls];
            if ((train_mask & ClassMasks[cls])
                && ExperienceForLevel(CurrentPlayer, level + 1, cls) > best) {
                best = ExperienceForLevel(CurrentPlayer, level + 1, cls);
                best_cls = cls;
            }
        }
        if (best > 0) {
            train_mask |= ClassMasks[best_cls];
            level = CurrentPlayer->level[best_cls];
            next = ExperienceForLevel(CurrentPlayer, level + 2, best_cls);
            if (next > 0 && next > exp_cap)
                exp_cap = next - 1;
        }
    }
    if (exp_cap > 0 && !IsModifyingNewCharacter()
        && exp_cap < (int32_t)CurrentPlayer->experience)
        CurrentPlayer->experience = exp_cap;

    if (!FreeTraining && train_mask == 0) {
        TrainingRefused = 1;
        CurrentPlayer->can_advance_level = 0;
        if (!IsModifyingNewCharacter())
            ShowMessageLine((int32_t)MsgNotEnoughExperience, 4, 0);
        return;
    }

    if (!IsModifyingNewCharacter()) {
        /* "<name> will become: a level N <class> and a level ..." */
        ClearTextArea(1, 1, 38, 22);
        row = 4;
        PrintPlayerName(CurrentPlayer, 4, row, 0);
        PrintAt(StrLength((int32_t)CurrentPlayer->name) + 4, row, 10, 0, (int32_t)MsgWillBecome);
        for (cls = 0; cls < NUM_CLASSES; cls++) {
            if (CurrentPlayer->level[cls] == 0 || !(ClassMasks[cls] & train_mask))
                continue;
            row++;
            if (row == 5)
                text = (char *)FormatText((int32_t)FmtFirstNewLevel,
                                          ByteToText(CurrentPlayer->level[cls] + 1),
                                          ClassNames[cls]);
            else
                text = (char *)FormatText((int32_t)FmtNextNewLevel,
                                          ByteToText(CurrentPlayer->level[cls] + 1),
                                          ClassNames[cls]);
            PrintAt(6, row, 10, 0, (int32_t)text);
        }
        /* the original also pushes a word 1 the function does not read */
        if (!AskYesNo((uint8_t *)MsgWishToTrain))
            return;
        ShowStatus((int32_t)MsgCongratulations);
    }

    class_count = 0;
    old_mage_level = CurrentPlayer->level[CL_MAGE];
    CurrentPlayer->weapon_mask = 0;
    for (cls = 0; cls < NUM_CLASSES; cls++) {
        if (CurrentPlayer->level[cls] == 0)
            continue;
        class_count++;
        if (ClassMasks[cls] & train_mask)
            CurrentPlayer->level[cls]++;
    }
    UpdateClassAbilities(CurrentPlayer);

    if (!IsModifyingNewCharacter()) {
        /* a new magic-user level (or a ranger above 8) teaches a spell */
        if (CurrentPlayer->level[CL_MAGE] > old_mage_level
            || CurrentPlayer->level[CL_RANGER] > 8) {
            spell_cursor = 0xffff;
            do {
                spell = ChooseSpell(4, 4, (uint8_t *)&spell_cursor, (int32_t)&more_spells);
            } while (spell == 0 && more_spells != 0);
            if (spell != 0)
                CurrentPlayer->known_spells[(spell - 1) / 8] |= BitMasks[(spell - 1) % 8];
        }
        if (FormerClassActive(CurrentPlayer)) {
            if (CurrentPlayer->level_former[CL_RANGER] != 0
                && !FindEffect(CurrentPlayer, EF_RANGER_FORMER, found))
                AddEffect(CurrentPlayer, EF_RANGER_FORMER, 0, FOREVER, 0);
            if (CurrentPlayer->level_former[CL_PALADIN] != 0
                && !FindEffect(CurrentPlayer, EF_PALADIN_FORMER, found))
                AddEffect(CurrentPlayer, EF_PALADIN_FORMER, 0, FOREVER, 0);
        }
    }
    if (CurrentPlayer->highest_level > CurrentPlayer->dual_class_level)
        AdjustLevelHitPoints(CurrentPlayer, train_mask, class_count, 1);
    CurrentPlayer->can_advance_level = CanAdvanceLevel(CurrentPlayer);
}

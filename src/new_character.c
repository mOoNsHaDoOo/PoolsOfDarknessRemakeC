/* new_character.c - module m1d9a4 ($1D9A4-$1E6C4) of the original program.
 *
 * Making a character: the combat icon editor (its pages and the undo
 * copies), the first levels of the classes, the limits of the ability
 * scores by race, sex, class and age, the racial abilities, the name.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t IconEditorDone;            /* $74994 leave the editor */
extern struct Player *IconSpareCopy;    /* $74996 spare copy of the character (undo) */
extern struct Player *IconUndoBuffer;   /* $7499A the character when the editor started */
extern int16_t  EditorTextColour;          /* $7499E */
extern uint16_t SavedIconSlot;            /* $749A0 icon slot of the character, kept during the editor */
extern uint8_t IconEditorMode;            /* $749B2 page of the editor: 0 main, 1 heads, 2 bodies */
extern uint8_t EditorCancelled;           /* $76E82 "Exit": the changes are dropped */

extern struct RaceAges RaceAgeTable[];          /* $7119C */
extern struct RaceLimits RaceAbilityLimits[];   /* $71040 */
extern struct ClassMinimums ClassMinAbilities[]; /* $711D8 */

extern __far char MsgCharacterName[];   /* $1E6B4 */

#define PLAYER_SIZE      0x194  /* bytes of a Player record */
#define ICON_SLOT_EDITED 0x0f   /* icon slot used by the editor */
#define ICON_SMALL       1
#define ICON_LARGE       2

/* Player.char_class */
enum { CC_CLERIC, CC_KNIGHT, CC_FIGHTER, CC_PALADIN, CC_RANGER, CC_MAGE, CC_THIEF,
       CC_MONK, CC_CLERIC_FIGHTER, CC_CLERIC_FIGHTER_MAGE, CC_CLERIC_RANGER,
       CC_CLERIC_MAGE, CC_CLERIC_THIEF, CC_FIGHTER_MAGE, CC_FIGHTER_THIEF,
       CC_FIGHTER_MAGE_THIEF, CC_MAGE_THIEF };

/* Player.race */
enum { RACE_ELF, RACE_HALF_ELF, RACE_DWARF, RACE_GNOME, RACE_HALFLING, RACE_HUMAN };

/* permanent effects given at creation (no names in EffectNames) */
#define EF_RANGER_TRAIT      0x69
#define EF_ELF_TRAIT         0x5f
#define EF_HALF_ELF_TRAIT    0x12
#define EF_DWARF_TRAIT       0x2f
#define EF_DWARF_TRAIT_2     0x1a
#define EF_GNOME_TRAIT       0x30
#define EF_GNOME_TRAIT_2     0x07
#define EF_SHORT_RACE_SAVES  0x61   /* dwarves, gnomes, halflings */

#define START_XP_DOUBLE      750000L  /* multi-class characters start with experience */
#define START_XP_TRIPLE      500000L

/* the minimum of the character's class for an ability */
#define CLASS_MIN(pl, ab)    (ClassMinAbilities[(int8_t)(pl)->char_class].ability[ab])

#define PERMANENT(pl, ef)    AddEffect((pl), (ef), 0, 0xff, 0)

/*
 * EditCombatIcon   [$1d9a4]
 * The combat icon editor: keeps two copies of the character (for undo
 * and for "Exit"), runs the main page or the picker pages until done,
 * then puts the icon slot back.  Returns 1 unless the player left with
 * "Exit" (the character is then restored).
 */
int8_t EditCombatIcon(void)
{
    volatile int32_t frame_link;    /* the frame pointer of the original:
                                 * keeps the two copies at the same
                                 * stack addresses (they are stored in
                                 * globals, the test compares them) */
    struct Player undo_copy;
    struct Player spare_copy;

    frame_link = 0;
    LoadCharacterIcon(1);
    SavedIconSlot = CurrentPlayer->icon_slot;
    CurrentPlayer->icon_slot = ICON_SLOT_EDITED;
    IconUndoBuffer = &undo_copy;
    MoveMem((uint8_t *)CurrentPlayer, (uint8_t *)IconUndoBuffer, PLAYER_SIZE);
    IconSpareCopy = &spare_copy;
    MoveMem((uint8_t *)CurrentPlayer, (uint8_t *)IconSpareCopy, PLAYER_SIZE);
    EditorCancelled = 0;
    IconEditorDone = 0;
    IconEditorMode = 0;

    while (!IconEditorDone) {
        switch (IconEditorMode) {
        case 0:  IconEditorDone = IconEditorMain(); break;
        case 1:  ChooseIconHead(); break;
        case 2:  ChooseIconBody(); break;
        default: IconEditorMode = 0; break;
        }
    }

    if (EditorCancelled)
        MoveMem((uint8_t *)IconUndoBuffer, (uint8_t *)CurrentPlayer, PLAYER_SIZE);
    CurrentPlayer->icon_slot = (uint8_t)SavedIconSlot;
    LoadCharacterIcon(1);
    return (int8_t)!EditorCancelled;
}

/*
 * SetStartingLevels   [$1da82]
 * Level 1 in each class of the character.  Paladins can cure disease
 * once and are protected from evil, rangers get their trait; the
 * multi-class characters start with 750000 experience points (500000
 * for three classes).
 */
void SetStartingLevels(Player *pl)
{
    switch ((int8_t)pl->char_class) {
    case CC_CLERIC:
    case CC_FIGHTER:
    case CC_MAGE:
    case CC_THIEF:
        pl->level[(int8_t)pl->char_class] = 1;
        break;
    case CC_PALADIN:
        pl->cure_disease_uses = 1;
        pl->level[CL_PALADIN] = 1;
        PERMANENT(pl, EF_PROTECTED_FROM_EVIL);
        break;
    case CC_RANGER:
        pl->level[CL_RANGER] = 1;
        PERMANENT(pl, EF_RANGER_TRAIT);
        break;
    case CC_CLERIC_FIGHTER:
        pl->level[CL_CLERIC] = 1;
        pl->level[CL_FIGHTER] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_CLERIC_FIGHTER_MAGE:
        pl->level[CL_CLERIC] = 1;
        pl->level[CL_FIGHTER] = 1;
        pl->level[CL_MAGE] = 1;
        pl->experience = START_XP_TRIPLE;
        break;
    case CC_CLERIC_RANGER:
        pl->level[CL_CLERIC] = 1;
        pl->level[CL_RANGER] = 1;
        PERMANENT(pl, EF_RANGER_TRAIT);
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_CLERIC_MAGE:
        pl->level[CL_CLERIC] = 1;
        pl->level[CL_MAGE] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_CLERIC_THIEF:
        pl->level[CL_CLERIC] = 1;
        pl->level[CL_THIEF] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_FIGHTER_MAGE:
        pl->level[CL_FIGHTER] = 1;
        pl->level[CL_MAGE] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_FIGHTER_THIEF:
        pl->level[CL_FIGHTER] = 1;
        pl->level[CL_THIEF] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    case CC_FIGHTER_MAGE_THIEF:
        pl->level[CL_FIGHTER] = 1;
        pl->level[CL_MAGE] = 1;
        pl->level[CL_THIEF] = 1;
        pl->experience = START_XP_TRIPLE;
        break;
    case CC_MAGE_THIEF:
        pl->level[CL_MAGE] = 1;
        pl->level[CL_THIEF] = 1;
        pl->experience = START_XP_DOUBLE;
        break;
    }
}

/*
 * ApplyAbilityLimits   [$1dc30]
 * Adjusts one ability score of a new character: the changes of age
 * (middle age, old, venerable, ancient), then the minimum and maximum of
 * his race (strength also by sex) and the minimum of his class.  A
 * fighter, ranger, paladin or knight with strength 18 rolls his
 * exceptional strength, up to the maximum of race and sex.
 */
void ApplyAbilityLimits(int16_t ability, Player *pl)
{
    int8_t ab = (int8_t)ability;
    int8_t race = pl->race;
    int8_t sex = pl->sex;
    uint8_t *score = &pl->ability[ab].current;
    struct RaceAges *ages = &RaceAgeTable[race];
    struct RaceLimits *lim = &RaceAbilityLimits[race];

    switch (ab) {
    case AB_STR:
        if (*score != 0 && pl->age > ages->middle_age)
            (*score)++;
        if (*score != 0 && pl->age > ages->old)
            (*score)--;
        if (*score != 0 && pl->age > ages->venerable)
            *score -= 2;
        if (*score != 0 && pl->age > ages->ancient)
            (*score)--;
        if (*score < lim->str_min[sex])
            *score = lim->str_min[sex];
        if (*score > lim->str_max[sex])
            *score = lim->str_max[sex];
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        if (pl->ability[AB_STR].current == 18 &&
            (pl->level[CL_FIGHTER] != 0 || pl->level[CL_RANGER] != 0 ||
             pl->level[CL_PALADIN] != 0 || pl->level[CL_KNIGHT] != 0)) {
            pl->exc_strength = (uint8_t)(Random(100) + 1);
            if (pl->exc_strength > lim->exc_str_max[sex])
                pl->exc_strength = lim->exc_str_max[sex];
        }
        break;
    case AB_INT:
        if (pl->age > ages->old)
            (*score)++;
        if (pl->age > ages->ancient)
            (*score)++;
        if (*score < lim->int_min)
            *score = lim->int_min;
        if (*score > lim->int_max)
            *score = lim->int_max;
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        break;
    case AB_WIS:
        if (pl->age <= ages->middle_age)
            (*score)--;
        if (pl->age > ages->old)
            (*score)++;
        if (pl->age > ages->venerable)
            (*score)++;
        if (pl->age > ages->ancient)
            (*score)++;
        if (*score < lim->wis_min)
            *score = lim->wis_min;
        if (*score > lim->wis_max)
            *score = lim->wis_max;
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        /* sic: meant for the cleric classes, but no class is both <= 8
         * and >= 12, so it never happens */
        if (*score < 13 && (int8_t)pl->char_class <= CC_CLERIC_FIGHTER &&
            (int8_t)pl->char_class >= CC_CLERIC_THIEF)
            *score = 13;
        break;
    case AB_DEX:
        if (pl->age > ages->venerable)
            *score -= 2;
        if (pl->age > ages->ancient)
            (*score)--;
        if (*score < lim->dex_min)
            *score = lim->dex_min;
        if (*score > lim->dex_max)
            *score = lim->dex_max;
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        break;
    case AB_CON:
        if (pl->age > ages->old)
            (*score)--;
        if (pl->age > ages->venerable)
            (*score)--;
        if (pl->age > ages->ancient)
            (*score)--;
        if (*score < lim->con_min)
            *score = lim->con_min;
        if (*score > lim->con_max)
            *score = lim->con_max;
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        break;
    case AB_CHA:
        if (*score < lim->cha_min)
            *score = lim->cha_min;
        if (*score > lim->cha_max)
            *score = lim->cha_max;
        if (*score < CLASS_MIN(pl, ab))
            *score = CLASS_MIN(pl, ab);
        break;
    }
}

/*
 * ApplyRaceTraits   [$1e524]
 * Size of the combat icon and permanent racial abilities.
 */
void ApplyRaceTraits(Player *pl)
{
    switch ((int8_t)pl->race) {
    case RACE_ELF:
        pl->icon_size = ICON_LARGE;
        PERMANENT(pl, EF_ELF_TRAIT);
        break;
    case RACE_HALF_ELF:
        pl->icon_size = ICON_LARGE;
        PERMANENT(pl, EF_HALF_ELF_TRAIT);
        break;
    case RACE_DWARF:
        pl->icon_size = ICON_SMALL;
        PERMANENT(pl, EF_DWARF_TRAIT);
        PERMANENT(pl, EF_DWARF_TRAIT_2);
        PERMANENT(pl, EF_SHORT_RACE_SAVES);
        break;
    case RACE_GNOME:
        pl->icon_size = ICON_SMALL;
        PERMANENT(pl, EF_GNOME_TRAIT);
        PERMANENT(pl, EF_GNOME_TRAIT_2);
        PERMANENT(pl, EF_SHORT_RACE_SAVES);
        break;
    case RACE_HALFLING:
        pl->icon_size = ICON_SMALL;
        PERMANENT(pl, EF_SHORT_RACE_SAVES);
        break;
    default:
        pl->icon_size = ICON_LARGE;
        break;
    }
}

/*
 * AskCharacterName   [$1e640]
 * Asks the name until it is not empty (unless the input was cancelled)
 * and, as a file name, does not start with a digit.  Returns whether the
 * last input was accepted.
 */
int8_t AskCharacterName(Player *pl)
{
    int8_t file_name[16];

    for (;;) {
        strcpy(pl->name, (char *)InputTextLine((int32_t)MsgCharacterName, 10, 0, 15));
        strcpy((char *)file_name, pl->name);
        MakeFileName((uint8_t *)file_name);
        if (file_name[0] == '\0' && LastInputAccepted())
            continue;
        if (file_name[0] < '0' || file_name[0] > '9')
            return LastInputAccepted();
    }
}

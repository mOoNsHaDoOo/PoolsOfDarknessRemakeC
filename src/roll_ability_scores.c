/* roll_ability_scores.c - module m1e7ae ($1E7AE-$1F6A4) of the original program.
 *
 * Making a character: rolling the ability scores and the starting age,
 * the first data of the chosen class, and the callbacks of the race,
 * alignment, sex and class gadgets of the creation screen (the classes
 * a race may take, the alignments a class may have).
 * The module starts with the end of the "Exit" text of the roll buttons
 * ($1E7AE) and has two small texts at $1EB3A, taken for code by the
 * disassembler: those stay in assembler.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_game.h"

extern struct Player *NewCharacter;     /* $76E8C the character being made */
extern int16_t  RollScoresChoice;          /* $76E88 button under the scores */
extern int8_t  TrainingRefused;       /* $76E8A set when the training of the new character is over */
extern uint8_t FreeTraining;              /* $76E8B */
extern uint8_t ModifyingNewCharacter;     /* $749C0 */
extern uint8_t EditorCancelled;           /* $76E82 the creation was cancelled */
extern int16_t  CreationLabelColour;       /* $749B4 */
extern int16_t  ClassListChoice;           /* $749B6 class gadget chosen (class + 1) */
extern uint16_t AlignmentMoralAxis;        /* $749BA 1 good, 2 neutral, 3 evil */
extern uint16_t AlignmentLawAxis;          /* $749BC 1 lawful, 2 neutral, 3 chaotic */
extern uint8_t ClassAlignmentCount;       /* $76E90 alignments allowed to the class */
extern int8_t  AlignmentAllowed;          /* $76E91 */
extern uint8_t MoralAxisFitFound;         /* $76E92 */
extern uint8_t LawAxisFitFound;           /* $76E94 */
extern int16_t  SexChoice;                 /* $749B8 sex gadget chosen (sex + 1) */
extern int16_t  RaceChoice;                /* $749BE race gadget chosen (race + 1) */
extern uint8_t MoralAxisTry;              /* $76E93 good/evil step tried */
extern uint8_t LawAxisTry;                /* $76E95 law/chaos step tried */
extern uint8_t ClassAlignmentRowBase;     /* $70E26 first row of ClassAlignmentTable (always 0 here) */
extern struct RaceStartingAges StartingAgeBase[];  /* $710F4 */
extern struct RaceClasses RaceClassLists[];        /* $710A0 */
extern struct ClassAlignments ClassAlignmentTable[];  /* $7123E */
extern struct ClassThac0 ClassThac0Table[];        /* $71DE0 */
extern uint8_t ClassWeaponMasks[];        /* $71E7A weapons usable by each class */

extern __far char LevelSeparatorText[]; /* $1EB3A */
extern __far char LevelsEndText[];      /* $1EB3C */
extern __far char LabelPickRace[];      /* $1F69A */
extern __far char LabelPickAlignment[]; /* $1F6A4 */
extern __far char LabelPickGender[];    /* $1F6B3 */
extern __far char LabelPickClass[];     /* $1F6BF */

/* Player.char_class */
enum { CC_CLERIC, CC_KNIGHT, CC_FIGHTER, CC_PALADIN, CC_RANGER, CC_MAGE, CC_THIEF,
       CC_MONK, CC_CLERIC_FIGHTER, CC_CLERIC_FIGHTER_MAGE, CC_CLERIC_RANGER,
       CC_CLERIC_MAGE, CC_CLERIC_THIEF, CC_FIGHTER_MAGE, CC_FIGHTER_THIEF,
       CC_FIGHTER_MAGE_THIEF, CC_MAGE_THIEF, CC_COUNT };

enum { RACE_ELF, RACE_HALF_ELF, RACE_DWARF, RACE_GNOME, RACE_HALFLING, RACE_HUMAN };

/* buttons under the scores (AskRollScoresChoice) */
#define ROLL_DONE        0
#define ROLL_REROLL      1
#define ROLL_MODIFY      2
#define ROLL_EXIT        3

/* gadgets of the creation screen */
#define GAD_CLASS_LIST   0x0a   /* radio group of the classes */
#define GAD_CLASS(c)     (0x0b + (c))
#define GAD_LAW_AXIS     0x1c   /* radio group lawful / neutral / chaotic */
#define GAD_LAWFUL       0x1d
#define GAD_LAW_NEUTRAL  0x1e
#define GAD_CHAOTIC      0x1f
#define GAD_MORAL_AXIS   0x20   /* radio group good / neutral / evil */
#define GAD_MORAL(m)     (0x20 + (m))

/* GadgetMessage messages */
#define GM_DISABLE       0x10
#define GM_ENABLE        0x18
#define GM_SET_VALUE     4

#define NO_CLASS         0xff
#define SPELLS_PER_LEVEL 27     /* Player.spells_per_level */
#define START_PLATINUM   200

#define CLASS_ROW(pl)        (ClassAlignmentRowBase + (int8_t)(pl)->char_class)
#define ALIGNMENT(law, moral)  ((uint8_t)((law) * 3 + (moral) - 4))
#define ALLOWED_ALIGNMENT(pl, i)  (ClassAlignmentTable[CLASS_ROW(pl)].alignment[i])

/* the character knows spell n: bit (n-1) % 8 of known_spells[(n-1) / 8] */
#define LEARN_SPELL(pl, n) \
    ((pl)->known_spells[((n) - 1) / 8] |= BitMasks[((n) - 1) % 8])

/*
 * RollAbilityScores   [$1e7b2]
 * Rolls the six abilities (the best of six 3d6+1, with the racial
 * adjustments: elves dex +1 con -1, dwarves con +1 cha -1, halflings
 * str -1 dex +1) within the limits, gives the base values of a first
 * level character, the first cleric spells, the hit points, then lets
 * the training hall train him to his levels and shows the result.
 */
void RollAbilityScores(Player *pl)
{
    int8_t cls, ab;
    uint8_t roll_no, roll, classes;
    uint8_t saved_training, saved_free;
    int8_t any;
    char levels[41];

    for (cls = 0; cls <= 6; cls++) {
        if (CurrentPlayer->level[cls] != 0)
            CurrentPlayer->level[cls] = 1;
    }

    pl->exc_strength = 0;
    for (ab = 0; ab <= 5; ab++) {
        pl->ability[ab].current = 0;
        for (roll_no = 1; roll_no <= 6; roll_no++) {
            roll = (uint8_t)(RollDice(3, 6) + 1);
            switch ((int8_t)pl->race) {
            case RACE_ELF:
                if (ab == AB_DEX)
                    roll++;
                else if (ab == AB_CON)
                    roll--;
                break;
            case RACE_DWARF:
                if (ab == AB_CON)
                    roll++;
                else if (ab == AB_CHA)
                    roll--;
                break;
            case RACE_HALFLING:
                if (ab == AB_STR)
                    roll--;
                else if (ab == AB_DEX)
                    roll++;
                break;
            }
            if (pl->ability[ab].current < roll)
                pl->ability[ab].current = roll;
        }
        ApplyAbilityLimits(ab, pl);
        pl->ability[ab].base = pl->ability[ab].current;
        if (ab == AB_STR)
            pl->exc_strength_base = pl->exc_strength;
        PrintAbilityScore(ab, 0);
    }

    pl->hp = pl->hp_max;
    pl->attacks_base[0] = 2;
    pl->damage_dice_base[0] = 1;
    pl->damage_sides_base[0] = 2;
    pl->movement_base = 12;

    /* spells: a pure cleric knows all the first level spells */
    classes = 0;
    SetMem(pl->spells_per_level, SPELLS_PER_LEVEL, 0);
    for (cls = 0; cls <= 6; cls++) {
        if (pl->level[cls] == 0)
            continue;
        if (cls == CL_CLERIC) {
            pl->spells_per_level[SLOTS(SPELLS_CLERIC, 1)] = 2;
            ComputeClericSpells(pl);
            for (LoopCounter = 1; LoopCounter <= 0x7e; LoopCounter++) {
                if (pl->char_class == CC_CLERIC && SpellTable[LoopCounter].spell_level == 1)
                    LEARN_SPELL(pl, LoopCounter);
            }
        }
        classes++;
    }

    pl->platinum = START_PLATINUM;
    pl->hp_max = 0;
    pl->hp_base = 0;
    pl->hp = 0;
    AdjustLevelHitPoints(pl, 0xff, classes, 1);

    /* train the new character to his levels, for free */
    saved_training = GameVars->training_allowed;
    GameVars->training_allowed = 0xff;
    TrainingRefused = 0;
    ModifyingNewCharacter = 1;
    saved_free = FreeTraining;
    FreeTraining = 0;
    do {
        TrainCharacter();
    } while (TrainingRefused == 0);
    FreeTraining = saved_free;
    GameVars->training_allowed = saved_training;
    ModifyingNewCharacter = 0;

    /* the levels, as "1/1/2 " */
    any = 0;
    levels[0] = '\0';
    for (cls = 0; cls <= 6; cls++) {
        if (CurrentPlayer->level[cls] != 0 ||
            ((uint8_t)DualClassLevel(CurrentPlayer) > CurrentPlayer->level_former[cls] &&
             CurrentPlayer->level_former[cls] != 0)) {
            if (any)
                StrCat((int32_t)levels, (int32_t)LevelSeparatorText);
            StrCat((int32_t)levels, ByteToText((uint16_t)CurrentPlayer->level[cls] +
                                            CurrentPlayer->level_former[cls]));
            any = 1;
        }
    }
    StrCat((int32_t)levels, (int32_t)LevelsEndText);
    PrintAt(7, 7, 15, 0, (int32_t)levels);
    ShowCombatStats();
    ShowMoney();
}

/*
 * RollStartingAge   [$1eb3e]
 * The starting age (a single class: base + dice + 10; a multi-class
 * character: base + the highest roll of his oldest class), then the
 * ability scores until the player is done (Reroll rolls again, Modify
 * edits them).  Returns 0 when he leaves with Exit, else 1 with the
 * rolled scores as the base values.
 */
int8_t RollStartingAge(Player *pl)
{
    int8_t race = pl->race;
    int8_t cls = pl->char_class;
    struct StartingAge *age;
    int8_t ab;

    if (cls <= CC_THIEF) {
        age = &StartingAgeBase[race].cls[cls];
        pl->age = RollDice(age->dice, age->sides) + age->base + 10;
    } else {
        switch (cls) {
        case CC_CLERIC_FIGHTER:
        case CC_CLERIC_FIGHTER_MAGE:
        case CC_CLERIC_RANGER:
        case CC_CLERIC_MAGE:
        case CC_CLERIC_THIEF:
            age = &StartingAgeBase[race].cls[CC_CLERIC];
            pl->age = age->sides * age->dice + age->base;
            break;
        case CC_FIGHTER_MAGE:
        case CC_FIGHTER_MAGE_THIEF:
        case CC_MAGE_THIEF:
            age = &StartingAgeBase[race].cls[CC_MAGE];
            pl->age = age->sides * age->dice + age->base;
            break;
        case CC_FIGHTER_THIEF:
            age = &StartingAgeBase[race].cls[CC_FIGHTER];
            pl->age = age->sides * age->dice + age->base;
            break;
        }
    }

    CurrentPlayer = pl;
    ShowCharacterSheet();
    RollAbilityScores(pl);
    do {
        AskRollScoresChoice();
        if (RollScoresChoice == ROLL_MODIFY) {
            SetModifyingNewCharacter(1);
            ModifyCharacter();
            SetModifyingNewCharacter(0);
            ShowCharacterSheet();
        }
        if (RollScoresChoice == ROLL_REROLL) {
            RollAbilityScores(pl);
            FlushKeys();
        }
    } while (RollScoresChoice != ROLL_EXIT && RollScoresChoice != ROLL_DONE);

    if (RollScoresChoice == ROLL_EXIT)
        return 0;
    ShowCharacterSheet();
    for (ab = 0; ab <= 5; ab++)
        pl->ability[ab].base = pl->ability[ab].current;
    pl->exc_strength_base = pl->exc_strength;
    return 1;
}

/*
 * InitNewCharacterClass   [$1ef0e]
 * Racial abilities, first levels, thief skills, the best THAC0 and the
 * weapons of his classes, saving throws; he becomes the current player.
 */
void InitNewCharacterClass(void)
{
    int16_t cls;
    uint8_t thac0;

    ApplyRaceTraits(NewCharacter);
    NewCharacter->experience = 1500001L;
    NewCharacter->highest_level = 1;
    SetStartingLevels(NewCharacter);
    if (NewCharacter->level[CL_THIEF] != 0)
        ComputeThiefSkills(NewCharacter);
    NewCharacter->weapon_mask = 0;
    NewCharacter->thac0_base = 0;
    for (cls = 0; cls <= 6; cls++) {
        if (NewCharacter->level[cls] == 0)
            continue;
        thac0 = ClassThac0Table[cls].level[NewCharacter->level[cls]];
        if (thac0 > NewCharacter->thac0_base)
            NewCharacter->thac0_base = ClassThac0Table[cls].level[NewCharacter->level[cls]];
        NewCharacter->weapon_mask += ClassWeaponMasks[cls];
    }
    ComputeSavingThrows(NewCharacter);
    CurrentPlayer = NewCharacter;
}

/*
 * IconEditorCancel   [$1efec]
 * "Exit" of the creation screen.
 */
void IconEditorCancel(void)
{
    EditorCancelled = 1;
}

/*
 * SetAlignmentFromAxes   [$1eff4]
 * Alignment 0..8 from the two radio groups.
 */
void SetAlignmentFromAxes(void)
{
    NewCharacter->alignment = ALIGNMENT(AlignmentLawAxis, AlignmentMoralAxis);
}

/*
 * FixAlignmentForClass   [$1f016]
 * When the chosen alignment is not allowed to the class, the first
 * good/evil step that fits with the chosen law/chaos step; if none, the
 * default of the class.
 */
void FixAlignmentForClass(void)
{
    int8_t found;

    ClassAlignmentCount = ClassAlignmentTable[CLASS_ROW(NewCharacter)].count;
    AlignmentAllowed = 0;
    for (LoopCounter = 0; LoopCounter < ClassAlignmentCount && !AlignmentAllowed; LoopCounter++) {
        NewCharacter->alignment = ALIGNMENT(AlignmentLawAxis, AlignmentMoralAxis);
        if (ALLOWED_ALIGNMENT(NewCharacter, LoopCounter) == NewCharacter->alignment)
            AlignmentAllowed = 1;
    }
    if (AlignmentAllowed)
        return;

    found = 0;
    for (AlignmentMoralAxis = 1; AlignmentMoralAxis <= 3 && !found; AlignmentMoralAxis++) {
        NewCharacter->alignment = ALIGNMENT(AlignmentLawAxis, AlignmentMoralAxis);
        for (LoopCounter = 0; LoopCounter < ClassAlignmentCount && !found; LoopCounter++) {
            if (ALLOWED_ALIGNMENT(NewCharacter, LoopCounter) == NewCharacter->alignment)
                found = 1;
        }
    }
    AlignmentMoralAxis--;
    if (!found)
        DefaultAlignmentAxes();
}

/*
 * UpdateAlignmentGadgets   [$1f160]
 * Enables the good / neutral / evil buttons that give, with the chosen
 * law/chaos step, an alignment allowed to the class.  Leaves the last
 * one tried in the character's alignment.
 */
void UpdateAlignmentGadgets(void)
{
    uint8_t count = ClassAlignmentTable[CLASS_ROW(NewCharacter)].count;
    uint8_t moral;
    int8_t ok;

    for (moral = 1; moral <= 3; moral++) {
        ok = 0;
        for (LoopCounter = 0; LoopCounter < count && !ok; LoopCounter++) {
            NewCharacter->alignment = ALIGNMENT(AlignmentLawAxis, moral);
            if (ALLOWED_ALIGNMENT(NewCharacter, LoopCounter) == NewCharacter->alignment)
                ok = 1;
        }
        if (ok)
            GadgetMessage(GAD_MORAL(moral), GM_ENABLE);
        else
            GadgetMessage(GAD_MORAL(moral), GM_DISABLE);
    }
}

/*
 * DefaultAlignmentAxes   [$1f23a]
 * Lawful good, true neutral for the thief classes.
 */
void DefaultAlignmentAxes(void)
{
    switch ((uint16_t)(ClassListChoice - 1)) {
    case CC_THIEF:
    case CC_CLERIC_THIEF:
    case CC_FIGHTER_THIEF:
    case CC_FIGHTER_MAGE_THIEF:
    case CC_MAGE_THIEF:
        AlignmentLawAxis = 2;
        AlignmentMoralAxis = 2;
        break;
    case CC_CLERIC: case CC_KNIGHT: case CC_FIGHTER: case CC_PALADIN:
    case CC_RANGER: case CC_MAGE: case CC_MONK: case CC_CLERIC_FIGHTER:
    case CC_CLERIC_FIGHTER_MAGE: case CC_CLERIC_RANGER: case CC_CLERIC_MAGE:
    case CC_FIGHTER_MAGE:
        AlignmentLawAxis = 1;
        AlignmentMoralAxis = 1;
        break;
    }
}

/*
 * The function below is equivalent to the original but stays in assembler:
 * the differential test reads one word past the three arguments of
 * GadgetMessage, and there the original has its caller's stack while
 * SAS/C has the padding word it pushes to keep the stack long-aligned.
 * Enable it when tools/difftest.py stops comparing that word.
 */
#if 0
/*
 * UpdateClassGadgets   (assembler, $1f294)
 * A race was chosen: only the classes of the race stay enabled; if the
 * chosen class is not one of them, the first one is chosen.
 */
void UpdateClassGadgets(void)
{
    int8_t count;
    uint8_t first = NO_CLASS;
    int8_t found = 0;
    int8_t choice_lost = 0;
    uint8_t cls;

    NewCharacter->race = (uint8_t)(RaceChoice - 1);
    count = RaceClassLists[(int8_t)NewCharacter->race].count;
    for (cls = 0; cls < CC_COUNT; cls++) {
        for (LoopCounter = 0; LoopCounter < (uint8_t)count && !found; LoopCounter++) {
            if (RaceClassLists[(int8_t)NewCharacter->race].cls[LoopCounter] == cls) {
                if (first == NO_CLASS)
                    first = cls;
                found = 1;
            }
        }
        if (!found) {
            if (cls == ClassListChoice - 1)
                choice_lost = 1;
            GadgetMessage(GAD_CLASS(cls), GM_DISABLE);
        } else {
            GadgetMessage(GAD_CLASS(cls), GM_ENABLE);
        }
        found = 0;
    }
    if (choice_lost)
        GadgetMessage(GAD_CLASS_LIST, GM_SET_VALUE, first + 1);
    ClassAlignmentRowBase = 0;
}
#endif

/*
 * The function below is equivalent to the original but stays in assembler:
 * the differential test reads one word past the three arguments of
 * GadgetMessage, and there the original has its caller's stack while
 * SAS/C has the padding word it pushes to keep the stack long-aligned.
 * Enable it when tools/difftest.py stops comparing that word.
 */
#if 0
/*
 * LawChaosGadgetClick   (assembler, $1f38c)
 */
void LawChaosGadgetClick(void)
{
    UpdateAlignmentGadgets();
    FixAlignmentForClass();
    GadgetMessage(GAD_MORAL_AXIS, GM_SET_VALUE, AlignmentMoralAxis);
    SetAlignmentFromAxes();
}
#endif

/*
 * GoodEvilGadgetClick   [$1f3ac]
 */
void GoodEvilGadgetClick(void)
{
    SetAlignmentFromAxes();
}

/*
 * SexGadgetClick   [$1f3b2]
 */
void SexGadgetClick(void)
{
    NewCharacter->sex = (uint8_t)(SexChoice - 1);
}

/*
 * The function below is equivalent to the original but stays in assembler:
 * the differential test reads one word past the three arguments of
 * GadgetMessage, and there the original has its caller's stack while
 * SAS/C has the padding word it pushes to keep the stack long-aligned.
 * Enable it when tools/difftest.py stops comparing that word.
 */
#if 0
/*
 * ClassGadgetClick   (assembler, $1f3c4)
 * A class was chosen: paladins and knights can only be lawful; then the
 * alignment is moved to one the class may have (first along good/evil,
 * else along law/chaos, else the default) and the radio groups follow.
 */
void ClassGadgetClick(void)
{
    int8_t found;

    NewCharacter->char_class = (uint8_t)(ClassListChoice - 1);
    switch ((uint16_t)(ClassListChoice - 1)) {
    case CC_KNIGHT:
    case CC_PALADIN:
        GadgetMessage(GAD_LAWFUL, GM_ENABLE);
        GadgetMessage(GAD_LAW_NEUTRAL, GM_DISABLE);
        GadgetMessage(GAD_CHAOTIC, GM_DISABLE);
        break;
    case CC_MONK:
        break;
    case CC_CLERIC: case CC_FIGHTER: case CC_RANGER: case CC_MAGE: case CC_THIEF:
    case CC_CLERIC_FIGHTER: case CC_CLERIC_FIGHTER_MAGE: case CC_CLERIC_RANGER:
    case CC_CLERIC_MAGE: case CC_CLERIC_THIEF: case CC_FIGHTER_MAGE:
    case CC_FIGHTER_THIEF: case CC_FIGHTER_MAGE_THIEF: case CC_MAGE_THIEF:
        GadgetMessage(GAD_LAWFUL, GM_ENABLE);
        GadgetMessage(GAD_LAW_NEUTRAL, GM_ENABLE);
        GadgetMessage(GAD_CHAOTIC, GM_ENABLE);
        break;
    }

    ClassAlignmentCount = ClassAlignmentTable[CLASS_ROW(NewCharacter)].count;

    /* a good/evil step that fits with the chosen law/chaos step */
    MoralAxisFitFound = 0;
    for (MoralAxisTry = 1; MoralAxisTry <= 3 && !MoralAxisFitFound; MoralAxisTry++) {
        for (LoopCounter = 0; LoopCounter < ClassAlignmentCount && !MoralAxisFitFound; LoopCounter++) {
            NewCharacter->alignment = ALIGNMENT(AlignmentLawAxis, MoralAxisTry);
            if (ALLOWED_ALIGNMENT(NewCharacter, LoopCounter) == NewCharacter->alignment)
                MoralAxisFitFound = 1;
        }
    }
    MoralAxisTry--;

    if (MoralAxisFitFound) {
        FixAlignmentForClass();
    } else {
        /* else a law/chaos step that fits with the chosen good/evil step */
        LawAxisFitFound = 0;
        for (LawAxisTry = 1; LawAxisTry <= 3 && !LawAxisFitFound; LawAxisTry++) {
            for (LoopCounter = 0; LoopCounter < ClassAlignmentCount && !LawAxisFitFound; LoopCounter++) {
                NewCharacter->alignment = ALIGNMENT(LawAxisTry, AlignmentMoralAxis);
                if (ALLOWED_ALIGNMENT(NewCharacter, LoopCounter) == NewCharacter->alignment)
                    LawAxisFitFound = 1;
            }
        }
        LawAxisTry--;
        if (LawAxisFitFound)
            AlignmentLawAxis = LawAxisTry;
        else
            DefaultAlignmentAxes();
    }
    UpdateAlignmentGadgets();
    GadgetMessage(GAD_LAW_AXIS, GM_SET_VALUE, AlignmentLawAxis);
    GadgetMessage(GAD_MORAL_AXIS, GM_SET_VALUE, AlignmentMoralAxis);
}
#endif

/*
 * DrawCreationLabels   [$1f640]
 */
void DrawCreationLabels(void)
{
    DrawPlainFrame();
    PrintAtColour(0x1f46, 0x1f46, CreationLabelColour, (int32_t)LabelPickRace);
    PrintAtColour(0x1f68, 0x1f46, CreationLabelColour, (int32_t)LabelPickAlignment);
    PrintAtColour(0x1f8c, 0x1f46, CreationLabelColour, (int32_t)LabelPickGender);
    PrintAtColour(0x1f4c, 0x1f84, CreationLabelColour, (int32_t)LabelPickClass);
}

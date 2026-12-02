/* pick_race_class_screen.c - module m1f6ca ($1F6CA-$1FC96) of the original program.
 *
 * The creation screen of a new character: radio buttons for race, sex,
 * class, law/chaos and good/evil, "Done" and "Exit".  The druid, monk
 * and cleric/thief buttons exist but are hidden.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern struct Player *NewCharacter;     /* $76E8C the character being made */
extern uint8_t EditorCancelled;           /* $76E82 "Exit" was used */
extern int16_t  EditorTextColour;          /* $7499E */
extern int16_t  CreationLabelColour;       /* $749B4 */
extern int16_t  ClassListChoice;           /* $749B6 class radio buttons (class + 1) */
extern uint16_t AlignmentMoralAxis;        /* $749BA 1 good, 2 neutral, 3 evil */
extern uint16_t AlignmentLawAxis;          /* $749BC 1 lawful, 2 neutral, 3 chaotic */
extern int16_t  SexChoice;                 /* $749B8 sex radio buttons (sex + 1) */
extern int16_t  RaceChoice;                /* $749BE race radio buttons (race + 1) */

/* labels of the gadgets */
extern __far char RaceElfText[];              /* $1FB66 */
extern __far char RaceHalfElfText[];          /* $1FB6A */
extern __far char RaceDwarfText[];            /* $1FB73 */
extern __far char RaceGnomeText[];            /* $1FB79 */
extern __far char RaceHalflingText[];         /* $1FB7F */
extern __far char RaceHumanText[];            /* $1FB88 */
extern __far char SexMaleText[];              /* $1FB8E */
extern __far char SexFemaleText[];            /* $1FB93 */
extern __far char ClassClericText[];          /* $1FB9A */
extern __far char ClassDruidText[];           /* $1FBA1 */
extern __far char ClassFighterText[];         /* $1FBA7 */
extern __far char ClassPaladinText[];         /* $1FBAF */
extern __far char ClassRangerText[];          /* $1FBB7 */
extern __far char ClassMageText[];            /* $1FBBE */
extern __far char ClassThiefText[];           /* $1FBC9 */
extern __far char ClassMonkText[];            /* $1FBCF */
extern __far char ClassClericFighterText[];   /* $1FBD4 */
extern __far char ClassClericFighterMageText[];/* $1FBE3 */
extern __far char ClassClericRangerText[];    /* $1FBF6 */
extern __far char ClassClericMageText[];      /* $1FC04 */
extern __far char ClassClericThiefText[];     /* $1FC16 */
extern __far char ClassFighterMageText[];     /* $1FC23 */
extern __far char ClassFighterThiefText[];    /* $1FC36 */
extern __far char ClassFighterMageThiefText[];/* $1FC44 */
extern __far char ClassMageThiefText[];       /* $1FC56 */
extern __far char LawfulText[];  /* $1FC67 */
extern __far char LawNeutralText[];           /* $1FC6E */
extern __far char ChaoticText[];              /* $1FC76 */
extern __far char GoodText[];    /* $1FC7E */
extern __far char MoralNeutralText[];         /* $1FC83 */
extern __far char EvilText[];    /* $1FC8B */
extern __far char CreationDoneText[];         /* $1FC90 */
extern __far char CreationExitText[];         /* $1FC95 */

/* AddUiGadget takes a list of words and pointers, ended by 0 */
#define ADD_GADGETS      ((void (*)(int16_t, ...))AddUiGadget)
#define G_BUTTON         1      /* x, y, label */
#define G_RADIO_GROUP    2      /* number of buttons */
#define G_RADIO          3      /* x, y, label */
#define G_SET_FLAG(n)    (0x10 + (n))
#define G_HIDDEN         G_SET_FLAG(1)
#define G_HOTKEY         0x20
#define G_HOTKEY2        0x21
#define G_CALLBACK       0x22
#define G_VALUE          0x23   /* pointer to the value edited */
#define G_HEIGHT         0x24
#define G_COLOUR         0x26

#define LEFT_COLUMN      0x1f46
#define CLASS_COLUMN     0x1f86

#define RACE_HUMAN       5
#define CC_FIGHTER       2

/* one radio button with the text colour of the editor */
#define RADIO(x, y, label)  G_RADIO, (x), (y), (label), G_COLOUR, EditorTextColour

/*
 * PickRaceClassScreen   [$1f6ca]
 * Starts from a lawful good human male fighter and runs the gadgets
 * (their callbacks keep the choices consistent) until Done, which
 * initialises the class, or Exit.  Returns 0 after Exit.
 */
int8_t PickRaceClassScreen(void)
{
    EditorCancelled = 0;
    EditorTextColour = 10;
    CreationLabelColour = 15;
    DrawCreationLabels();
    UpdateScreen();
    RaceChoice = RACE_HUMAN + 1;
    AlignmentLawAxis = 1;
    AlignmentMoralAxis = 1;
    SexChoice = 1;
    ClassListChoice = CC_FIGHTER + 1;
    NewCharacter->race = RACE_HUMAN;
    NewCharacter->alignment = 0;
    NewCharacter->sex = 0;
    NewCharacter->char_class = CC_FIGHTER;
    InvalidateMenuBar();
    BeginGadgets();

    ADD_GADGETS(G_RADIO_GROUP, 6, G_CALLBACK, UpdateClassGadgets, G_VALUE, &RaceChoice,
                RADIO(0x1f4c, LEFT_COLUMN, RaceElfText),
                RADIO(0x1f50, LEFT_COLUMN, RaceHalfElfText),
                RADIO(0x1f54, LEFT_COLUMN, RaceDwarfText),
                RADIO(0x1f58, LEFT_COLUMN, RaceGnomeText),
                RADIO(0x1f5c, LEFT_COLUMN, RaceHalflingText),
                RADIO(0x1f60, LEFT_COLUMN, RaceHumanText),
                0);
    ADD_GADGETS(G_RADIO_GROUP, 2, G_CALLBACK, SexGadgetClick, G_VALUE, &SexChoice,
                RADIO(0x1f92, LEFT_COLUMN, SexMaleText),
                RADIO(0x1f96, LEFT_COLUMN, SexFemaleText),
                0);
    ADD_GADGETS(G_RADIO_GROUP, 17, G_CALLBACK, ClassGadgetClick, G_VALUE, &ClassListChoice,
                RADIO(0x1f52, CLASS_COLUMN, ClassClericText),
                RADIO(0x1f56, CLASS_COLUMN, ClassDruidText), G_HIDDEN,
                RADIO(0x1f56, CLASS_COLUMN, ClassFighterText),
                RADIO(0x1f5a, CLASS_COLUMN, ClassPaladinText),
                RADIO(0x1f5e, CLASS_COLUMN, ClassRangerText),
                0);
    ADD_GADGETS(RADIO(0x1f62, CLASS_COLUMN, ClassMageText),
                RADIO(0x1f66, CLASS_COLUMN, ClassThiefText),
                RADIO(0x1f6a, CLASS_COLUMN, ClassMonkText), G_HIDDEN,
                RADIO(0x1f6a, CLASS_COLUMN, ClassClericFighterText),
                RADIO(0x1f6e, CLASS_COLUMN, ClassClericFighterMageText),
                RADIO(0x1f72, CLASS_COLUMN, ClassClericRangerText),
                0);
    ADD_GADGETS(RADIO(0x1f76, CLASS_COLUMN, ClassClericMageText),
                RADIO(0x1f76, CLASS_COLUMN, ClassClericThiefText), G_HIDDEN,
                RADIO(0x1f7a, CLASS_COLUMN, ClassFighterMageText),
                RADIO(0x1f7e, CLASS_COLUMN, ClassFighterThiefText),
                RADIO(0x1f82, CLASS_COLUMN, ClassFighterMageThiefText),
                RADIO(0x1f86, CLASS_COLUMN, ClassMageThiefText),
                0);
    ADD_GADGETS(G_RADIO_GROUP, 3, G_CALLBACK, LawChaosGadgetClick, G_VALUE, &AlignmentLawAxis,
                RADIO(0x1f6e, LEFT_COLUMN, LawfulText),
                RADIO(0x1f72, LEFT_COLUMN, LawNeutralText),
                RADIO(0x1f76, LEFT_COLUMN, ChaoticText),
                G_RADIO_GROUP, 3, G_CALLBACK, GoodEvilGadgetClick, G_VALUE, &AlignmentMoralAxis,
                RADIO(0x1f7c, LEFT_COLUMN, GoodText),
                RADIO(0x1f80, LEFT_COLUMN, MoralNeutralText),
                RADIO(0x1f84, LEFT_COLUMN, EvilText),
                0);
    ADD_GADGETS(G_BUTTON, 0x1f9e, 0x1f44, CreationDoneText, G_SET_FLAG(4),
                    G_HOTKEY, 'D', G_HEIGHT, 4, G_CALLBACK, InitNewCharacterClass, G_SET_FLAG(5),
                G_BUTTON, 0x1f9e, 0x1f58, CreationExitText, G_SET_FLAG(4),
                    G_HOTKEY, 'E', G_HOTKEY2, '#', G_HEIGHT, 4,
                    G_CALLBACK, IconEditorCancel, G_SET_FLAG(5),
                0);
    DrawGadgets(1);
    RunGadgets(NULL);
    EndGadgets();
    return (int8_t)!EditorCancelled;
}

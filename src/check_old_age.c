/* check_old_age.c - module m13498 ($13498-$137FA) of the original program.
 *
 * End of a combat (clouds, charmed members, effects of the combat, icons)
 * and death of old age: once a year has passed, a party member older than
 * the limit of his race dies, with a farewell from the witnesses.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_shared.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char FmtThreeStrings[];    /* $137DE "%s%s%s" */
extern __far char TextFullStop[];       /* $137E5 ".\t" */
extern __far char FmtTwoStrings2[];     /* $137E8 "%s%s" */
extern __far char FmtTwoStrings3[];     /* $137ED "%s%s" */
extern __far char FmtThreeStrings2[];   /* $137F2 "%s%s%s" */

#define CLOUD_SIZE  0x22

/* SAS/C built-in: the value of a register (see CheckOldAge) */
extern long __builtin_getreg(int);
#define REG_D6  6

extern struct Cloud *CloudList;         /* $75B8E */
extern uint16_t CloudPool;                 /* $75B92 */
extern uint8_t EnemySideCount;            /* $75CF3 */
extern uint32_t CombatTilesetPic;          /* $75CF4 */
extern void (*ChooseSpellTargetsHook)(int16_t, int16_t, uint8_t *);  /* $75CF8 */
extern struct StudyState StudyState;   /* $75B81 */

extern uint16_t RaceMaxAge[];              /* $70CA4 oldest age of each race */

/* texts (DATA) */
extern uint8_t *TextPressToContinue;      /* $731BA prompt to go on */
extern uint8_t *TextLookingVeryOld;       /* $737D6 warning: the member is near his end */
extern uint8_t *TextStrainOfBattle;       /* $737DA first line of the death notice */
extern uint8_t *TextLastBreath;           /* $737DE second line, after the pronoun */
extern uint8_t *TextHe;                   /* $737E2 pronoun, male */
extern uint8_t *TextShe;                  /* $737E6 pronoun, female */
extern uint8_t *TextDiesFromAge;          /* $737EA cause of death */
extern uint8_t *TextNoWitness;            /* $737EE nobody alive saw it */
extern uint8_t *TextWitnessWeeps;         /* $737F2 after the name of the one witness */
extern uint8_t *TextMournersSearch;       /* $737F6 several witnesses: before the name */
extern uint8_t *TextMournersBody;         /* $737FA several witnesses: after the name */
#define STATUS_RUNNING   3      /* fled from the combat */
#define STATUS_OLD_AGE   8      /* KnockOut: dead of old age */
#define FIRST_COMBAT_ICON 0x94  /* icons $94-$98 loaded for the combat */
#define LAST_COMBAT_ICON  0x98

/* the text box of the death of old age */
#define BOX_LEFT    0x17
#define BOX_TOP     14
#define BOX_RIGHT   0x26
#define BOX_BOTTOM  0x15

static void clear_box(void)
{
    ClearTextArea(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM);
}

static void show_box(int16_t color, uint8_t *text)
{
    PrintTextBox(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, color, 0, 1, text);
    ShowMessageAndWait(10, 0, TextPressToContinue);
}

/*
 * CheckOldAgeStub   [$13498]
 * An empty function; nothing calls it.
 */
void CheckOldAgeStub(void)
{
}

/*
 * EndCombatCleanup   [$1349a]
 * Frees the clouds, sets charmed members in good shape as fled (when there
 * were enemies, else back to okay), drops the effects of the combat,
 * frees the combat pictures and restores the spell target chooser.
 */
void EndCombatCleanup(void)
{
    struct Cloud *next;
    struct Player *pl;
    uint8_t found[4];
    uint8_t icon;

    while (CloudList != NULL) {
        next = CloudList->next;
        PoolFree((int32_t)CloudList, CLOUD_SIZE, (uint8_t *)&CloudPool);
        CloudList = next;
    }
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (FindEffect(pl, EF_CHARMED, found) && pl->status == STATUS_OKAY) {
            if (EnemySideCount > 1)
                pl->status = STATUS_RUNNING;
            else
                pl->status = STATUS_OKAY;
        }
        DropEffects(pl);
    }
    FreeCombatTileset();
    for (icon = FIRST_COMBAT_ICON; icon <= LAST_COMBAT_ICON; icon++)
        FreeCombatIcon(icon);
    FreePicture((uint8_t *)&CombatTilesetPic);
    ChooseSpellTargetsHook = ChooseSpellTargets;
}

/*
 * CheckOldAge   [$13546]
 * For each member alive and in the party: within 10 years of the limit of
 * his race a warning; beyond it he dies (KnockOut) and the members still
 * standing mourn him.  The warning flag is computed only when the member
 * is not over the limit, otherwise it keeps its last value (in the
 * original, a register: for the first member it is whatever the caller
 * left there, read here at the start).
 */
void CheckOldAge(void)
{
    struct Player *pl, *other, *witness;
    uint8_t witnesses;
    int8_t too_old;
    int8_t nearly = (int8_t)__builtin_getreg(REG_D6);   /* see above */
    char pronoun[4];
    char text[41];

    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if ((int8_t)pl->status >= STATUS_DEAD || pl->turn->not_party == 1)
            continue;
        too_old = RaceMaxAge[(int8_t)pl->race] < pl->age;
        if (!too_old)
            nearly = (uint16_t)(RaceMaxAge[(int8_t)pl->race] - 10) < pl->age;
        if (nearly)
            PlayerMessage(pl, TextLookingVeryOld, 10, 1);
        if (!too_old)
            continue;

        clear_box();
        show_box(0xf, (uint8_t *)FormatText((int32_t)FmtThreeStrings, TextStrainOfBattle, pl->name,
                                          TextFullStop));
        clear_box();
        if (pl->sex == 0)
            strcpy(pronoun, (char *)TextHe);
        else
            strcpy(pronoun, (char *)TextShe);
        show_box(0xf, (uint8_t *)FormatText((int32_t)FmtTwoStrings2, pronoun, TextLastBreath));
        clear_box();
        KnockOut(pl, STATUS_OLD_AGE, (int32_t)TextDiesFromAge);

        witnesses = 0;
        for (other = PartyList; other != NULL; other = other->next) {
            if (other->active == 1 && other->status == STATUS_OKAY && other->combat_side != 1) {
                witnesses++;
                witness = other;
            }
        }
        switch (witnesses) {
        case 0:
            strcpy(text, (char *)TextNoWitness);
            break;
        case 1:
            strcpy(text, (char *)FormatText((int32_t)FmtTwoStrings3, witness->name, TextWitnessWeeps));
            break;
        default:
            strcpy(text, (char *)FormatText((int32_t)FmtThreeStrings2, TextMournersSearch, witness->name,
                                            TextMournersBody));
            break;
        }
        clear_box();
        show_box(9, (uint8_t *)text);
    }
    StudyState.year_passed = 0;
}

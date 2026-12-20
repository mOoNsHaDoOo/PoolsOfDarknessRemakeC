/* check_old_age.c - module m13498 ($13498-$137FA) of the original program.
 *
 * End of a combat (clouds, charmed members, effects of the combat, icons)
 * and death of old age: once a year has passed, a party member older than
 * the limit of his race dies, with a farewell from the witnesses.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_regs.h"
#include "pod_shared.h"
#include "pod_vars.h"
#include "pod_game.h"

extern __far char FmtThreeStrings[];    /* $137DE "%s%s%s" */
extern __far char TextFullStop[];       /* $137E5 ".\t" */
extern __far char FmtTwoStrings2[];     /* $137E8 "%s%s" */
extern __far char FmtTwoStrings3[];     /* $137ED "%s%s" */
extern __far char FmtThreeStrings2[];   /* $137F2 "%s%s%s" */


extern uint16_t RaceMaxAge[];              /* $70CA4 oldest age of each race */

/* texts (DATA) */
extern char *TextLookingVeryOld;          /* $737D6 warning: the member is near his end */
extern char *TextStrainOfBattle;          /* $737DA first line of the death notice */
extern char *TextLastBreath;              /* $737DE second line, after the pronoun */
extern char *TextHe;                      /* $737E2 pronoun, male */
extern char *TextShe;                     /* $737E6 pronoun, female */
extern char *TextDiesFromAge;             /* $737EA cause of death */
extern char *TextNoWitness;               /* $737EE nobody alive saw it */
extern char *TextWitnessWeeps;            /* $737F2 after the name of the one witness */
extern char *TextMournersSearch;          /* $737F6 several witnesses: before the name */
extern char *TextMournersBody;            /* $737FA several witnesses: after the name */
#define LAST_MISSILE_FRAME 0x98 /* entries ICON_SCRATCH..$98 of CombatIconPic: mirror, missiles */

/* the text box of the death of old age */
#define AGE_BOX_TOP     14
#define AGE_BOX_BOTTOM  0x15

#define SEX_MALE        0       /* Player.sex */

static void clear_box(void)
{
    ClearTextArea(PANEL_LEFT, AGE_BOX_TOP, BOX_RIGHT, AGE_BOX_BOTTOM);
}

static void show_box(int16_t colour, char *text)
{
    PrintTextBox(PANEL_LEFT, AGE_BOX_TOP, BOX_RIGHT, AGE_BOX_BOTTOM, colour, 0, 1, text);
    ShowMessageAndWait(COLOUR_NORMAL, 0, TextPressToContinue);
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
 * Frees the clouds, sets the charmed combatants still okay as fled when
 * more than one enemy is still standing (EnemySideCount > 1; otherwise
 * they stay okay), drops the effects of the combat of everybody, frees
 * the combat pictures (the tileset twice: FreeCombatTileset already
 * empties CombatTilesetPic) and restores the spell target chooser.
 */
void EndCombatCleanup(void)
{
    struct Cloud *next;
    struct Player *pl;
    struct Effect *found;
    uint8_t icon;

    while (CloudList != NULL) {
        next = CloudList->next;
        PoolFree(CloudList, sizeof(struct Cloud), &CloudPool);
        CloudList = next;
    }
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (FindEffect(pl, EF_CHARMED, &found) && pl->status == STATUS_OKAY) {
            if (EnemySideCount > 1)
                pl->status = STATUS_RUNNING;
            else
                pl->status = STATUS_OKAY;
        }
        DropEffects(pl);
    }
    FreeCombatTileset();
    for (icon = ICON_SCRATCH; icon <= LAST_MISSILE_FRAME; icon++)
        FreeCombatIcon(icon);
    FreePicture(&CombatTilesetPic);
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
            PlayerMessage(pl, TextLookingVeryOld, PANEL_MESSAGE_ROW, 1);
        if (!too_old)
            continue;

        clear_box();
        show_box(COLOUR_WHITE, FormatText(FmtThreeStrings, TextStrainOfBattle, pl->name,
                                          TextFullStop));
        clear_box();
        if (pl->sex == SEX_MALE)
            strcpy(pronoun, TextHe);
        else
            strcpy(pronoun, TextShe);
        show_box(COLOUR_WHITE, FormatText(FmtTwoStrings2, pronoun, TextLastBreath));
        clear_box();
        KnockOut(pl, STATUS_GONE, TextDiesFromAge);

        witnesses = 0;
        for (other = PartyList; other != NULL; other = other->next) {
            if (other->active == 1 && other->status == STATUS_OKAY &&
                other->combat_side != SIDE_MONSTERS) {
                witnesses++;
                witness = other;
            }
        }
        switch (witnesses) {
        case 0:
            strcpy(text, TextNoWitness);
            break;
        case 1:
            strcpy(text, FormatText(FmtTwoStrings3, witness->name, TextWitnessWeeps));
            break;
        default:
            strcpy(text, FormatText(FmtThreeStrings2, TextMournersSearch, witness->name,
                                            TextMournersBody));
            break;
        }
        clear_box();
        show_box(COLOUR_YELLOW, text);
    }
    StudyState.year_passed = 0;
}

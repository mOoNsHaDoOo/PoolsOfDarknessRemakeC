/* camp_fix_party.c - module m12372 ($12372-$12792) of the original program.
 *
 * The camp menu (view, magic, rest, alter, fix, load, save, exit) and its
 * "Fix" command: the healers of the party memorize their cure spells as
 * often as needed to heal every wound, then the spells that cure the other
 * ailments (drained levels, blindness, poison, petrification, death).
 * Each of the two steps takes time and the player may stop it.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"
#include "pod_keys.h"
#include "pod_game.h"

extern __far char MsgLoadUnsavedGame[]; /* $12774 */

/* DATA hunk objects not named yet (addresses of the original) */
extern uint8_t FixingInCamp;              /* $75B11 AskStopResting: the rest comes from "Fix" */
extern uint16_t RestSteps;                 /* $75B14 rest steps since the last natural healing */
extern char  CampPicFileName[];         /* $75B2B picture to show again after the camp */
extern uint8_t GameSaved;                 /* $75B42 the game has been saved */
extern uint8_t *TextCampTitle;            /* $733E6 title of the camp screen */
extern uint8_t *TextQuitGame;             /* $73322 "quit the game?" question */
extern uint8_t *CampMenuText;             /* $7359A entries of the camp menu */
extern uint8_t GameMode;                  /* $75B12 GM_ constants */
extern char  LoadedPicFileName[];       /* $75B16 */
extern uint8_t LoadedPicId;               /* $75B40 */
extern uint8_t SavedPicIndex;             /* $75B41 */
extern uint8_t PartyGone;                 /* $75B43 leave the adventure loop */


/* entries of the camp menu */
enum { CAMP_VIEW, CAMP_MAGIC, CAMP_REST, CAMP_ALTER, CAMP_FIX, CAMP_LOAD, CAMP_SAVE,
       CAMP_EXIT };

/*
 * The counters of CampFixParty, in the order of the original stack frame:
 * CampFix moves its restoration pointer instead of the counter (a slip of
 * the original), so after the first restoration it reads "drained", then
 * "cure4" and then what lies below the frame.  Keeping the counters in one
 * structure keeps those neighbours.
 */
struct FixCounters {
    uint16_t cure4;                /* heal spells (4d8+3 each) */
    uint16_t drained;              /* drained levels in the party (always 0) */
    uint16_t restoration;          /* restoration spells */
    uint16_t petrified;
    uint16_t stone_to_flesh;
    uint16_t poisoned;
    uint16_t neutralize_poison;
    uint16_t enfeebled;
    uint16_t heal;
    uint16_t blind;
    uint16_t cure_blindness;
    uint16_t cursed;
    uint16_t remove_curse;
    uint16_t dead;                 /* (always 0) */
    uint16_t raise_dead;
    uint16_t resurrection;
    struct RestTime saved_rest_time;  /* RestTimeField of the camp menu */
    uint16_t cure3;                /* cure critical wounds (3d8+3) */
    uint16_t cure2;                /* cure serious wounds (2d8+1) */
    uint16_t cure1;                /* cure light wounds (1d8) */
    uint16_t hit_points;           /* hit points the spells give */
};

#define REST_TIME_SIZE  sizeof(struct RestTime)

/* asks whether to stop the rest the "Fix" needs; non zero: stopped */
static int8_t fix_rest(void)
{
    int8_t stopped;

    FixingInCamp = 1;
    stopped = AskStopResting(0);
    FixingInCamp = 0;
    return stopped;
}

/*
 * CampFixParty   [$12372]
 * "Fix": first the hit points (the time the cure spells need, shortened
 * if they heal more than lost), then the other ailments.  *stopped is set
 * when the player interrupts the rest (or an encounter does).  Nothing
 * happens where magic does not work or when nobody is wounded.
 */
void CampFixParty(uint8_t *stopped)
{
    struct FixCounters c;

    if (GameVars->no_magic)
        return;
    c.raise_dead = 0;
    c.remove_curse = 0;
    c.cure_blindness = 0;
    c.heal = 0;
    c.neutralize_poison = 0;
    c.stone_to_flesh = 0;
    c.resurrection = 0;
    c.restoration = 0;
    *stopped = 0;
    c.hit_points = 0;
    if (PartyHitPointsLost() == 0)
        return;

    CountHealingSpells(&c.hit_points, &c.resurrection, &c.cure_blindness, &c.stone_to_flesh,
                       &c.remove_curse, &c.raise_dead, &c.neutralize_poison, &c.heal);
    MoveMem(&RestTimeField, (uint8_t *)&c.saved_rest_time, REST_TIME_SIZE);
    ComputeHealTime(&c.cure4, &c.cure3, &c.cure2, &c.cure1, &c.hit_points);
    *stopped = fix_rest();
    if (*stopped)
        return;

    /* the wounds */
    RollCampHealing(&c.hit_points, &c.cure4, &c.cure3, &c.cure2, &c.cure1);
    CampFix(&c.cure_blindness, &c.remove_curse, &c.raise_dead, &c.neutralize_poison,
            &c.stone_to_flesh, &c.heal, &c.restoration, &c.resurrection);
    DistributeHealing(&c.hit_points);
    ShowPartyList(CurrentPlayer);
    ShowPositionLine();
    MoveMem((uint8_t *)&c.saved_rest_time, &RestTimeField, REST_TIME_SIZE);

    /* the other ailments */
    MoveMem(&RestTimeField, (uint8_t *)&c.saved_rest_time, REST_TIME_SIZE);
    CountPartyAilments(&c.dead, &c.cursed, &c.blind, &c.enfeebled, &c.poisoned,
                       &c.petrified, &c.drained);
    ComputeCureTime(&c.cursed, &c.blind, &c.poisoned, &c.petrified, &c.enfeebled,
                    &c.dead, &c.drained, &c.cure_blindness, &c.remove_curse,
                    &c.neutralize_poison, &c.raise_dead, &c.stone_to_flesh, &c.heal,
                    &c.resurrection, &c.restoration);
    *stopped = fix_rest();
    if (*stopped)
        return;
    CampFix(&c.cure_blindness, &c.remove_curse, &c.raise_dead, &c.neutralize_poison,
            &c.stone_to_flesh, &c.heal, &c.restoration, &c.resurrection);
    ShowPartyList(CurrentPlayer);
    ShowPositionLine();
    MoveMem((uint8_t *)&c.saved_rest_time, &RestTimeField, REST_TIME_SIZE);
}

/*
 * CampMenu   [$12566]
 * The camp: until the party rested (*done set by the rest), "Exit" or
 * Esc.  "Rest" and "Fix" are hidden when resting here is sure to be
 * interrupted every turn.  "Load" leaves at once (asking first when the
 * game was not saved).
 */
void CampMenu(uint8_t *done)
{
    uint8_t old_mode;
    uint8_t choice;
    uint8_t highlight;
    uint8_t count;
    uint8_t view_result;          /* output of CharacterViewMenu, not used */

    old_mode = GameMode;
    GameMode = GM_CAMP;
    RestSteps = 0;
    SetMem(&RestTimeField, REST_TIME_SIZE, 0);
    strcpy(CampPicFileName, LoadedPicFileName);
    SavedPicIndex = LoadedPicId;
    RedrawScreen();
    ClearTextArea(1, 0x11, 0x26, 0x16);
    PrintAt(1, 0x12, 10, 0, (int32_t)TextCampTitle);
    CancelPartyPendingScribes();
    *done = 0;
    choice = 0xff;
    highlight = 1;

    while (!*done && choice != CAMP_EXIT) {
        SetMem(MenuEntries, 0x28, 0xff);
        count = 0;
        for (LoopCounter = 0; LoopCounter <= CAMP_EXIT; LoopCounter++) {
            if ((LoopCounter == CAMP_REST || LoopCounter == CAMP_FIX) &&
                GameVars->rest_encounter_chance >= 100 && GameVars->rest_encounter_period == 1)
                continue;
            MenuAddEntry(LoopCounter, &count);
        }
        MenuSelection = highlight;
        choice = WaitContinue((int32_t)EmptyTextPtr, CampMenuText, 1, 1);
        highlight = MenuSelection;
        if (SpecialChoiceFlag) {
            if (choice == KEY_ESC) {
                choice = CAMP_EXIT;
            } else {
                PrintPartyRow(CurrentPlayer, 0);
                CyclePartyMember(choice);
                PrintPartyRow(CurrentPlayer, 1);
            }
            continue;
        }
        switch (choice) {
        case CAMP_VIEW:
            CharacterViewMenu(&view_result);
            break;
        case CAMP_MAGIC:
            CampMagicMenu(done);
            break;
        case CAMP_REST:
            ComputeRestTime(done);
            break;
        case CAMP_ALTER:
            AltMenu();
            break;
        case CAMP_FIX:
            CampFixParty(done);
            break;
        case CAMP_LOAD:
            if (CurrentPlayer == NULL || GameSaved || AskYesNo((uint8_t *)MsgLoadUnsavedGame)) {
                SetLoadGameRequested(1);
                PartyGone = 1;
                return;
            }
            break;
        case CAMP_SAVE:
            ChooseSaveSlot();
            if (AskYesNo(TextQuitGame))
                QuitGame();
            break;
        }
        if (choice != CAMP_EXIT)
            ClearStatusLine();
    }
    CancelPartyPendingScribes();
    GameMode = old_mode;
    ShowPositionLine();
    ClearMessageArea();
    ClearStatusLine();
}

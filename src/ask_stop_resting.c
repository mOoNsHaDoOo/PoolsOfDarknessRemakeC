/* ask_stop_resting.c - module m131a2 ($131A2-$13498) of the original
 * program.
 *
 * Resting in camp.  Time passes in steps of 5 minutes until the rest time
 * runs out, the player presses a key and stops, or an encounter interrupts
 * the rest.  Every step heals (RestNaturalHealing) and lets the
 * characters study: after the hours of preparation (Player.rest_flag) each
 * selected spell takes 15 minutes per spell level to memorize or scribe.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern __far char MsgStopResting[];     /* $13464 */
extern __far char MsgReposeInterrupted[]; /* $13472 */

extern uint8_t RestInProgress;            /* $75B8A */
extern uint16_t RestDays;                  /* $757BA */
extern uint16_t RestEncounterCounter;      /* $75B8C rest steps since the last encounter check */
extern uint8_t MemberHasTimers[0x3d];     /* $75B44 per party member (from 1): has effects with a duration */
extern struct StudyState StudyState;   /* $75B81 */
/* member n (from 1) of the party */
#define StudyDelay(n)    StudyState.delay[(n) - 1]

#define STEPS_PER_HOUR       12     /* rest steps of 5 minutes */
#define STEPS_PER_LEVEL      3      /* 15 minutes per spell level */
#define REDRAW_STEPS         5      /* the rest time is redrawn every 5 steps */

/* the next spell of pl: learn the current one unless *learned is set,
 * return the level of the following one (scrolls first) */
static uint8_t study(struct Player *pl, uint8_t *learned)
{
    uint8_t level;

    level = ScribeNextScroll(pl, learned);
    if (level == 0)
        level = MemorizeNextSpell(pl, learned);
    return level;
}

/*
 * RestStudyTick   [$131a2]
 * One rest step of studying: a member whose delay runs out (and whose
 * preparation is over) learns his next spell and waits for the one after.
 */
void RestStudyTick(void)
{
    struct Player *pl;
    uint8_t member = 1;
    uint8_t learned;
    uint8_t level;

    for (pl = PartyList; pl != NULL; pl = pl->next, member++) {
        if (StudyDelay(member) > 0)
            StudyDelay(member)--;
        if (StudyDelay(member) == 0 && pl->rest_flag == 0) {
            learned = 0;
            level = study(pl, &learned);
            StudyDelay(member) = level * STEPS_PER_LEVEL;
        }
    }
}

/*
 * RestHourlyStudyTick   [$13234]
 * Counts the rest steps in *steps; every hour the preparation of each
 * member goes down by one hour, and when it is over the time of his first
 * spell starts (nothing is learned yet).
 */
void RestHourlyStudyTick(uint8_t *steps)
{
    struct Player *pl;
    uint8_t member;
    uint8_t learned;
    uint8_t level;

    (*steps)++;
    if (*steps < STEPS_PER_HOUR)
        return;
    *steps = 0;
    member = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next, member++) {
        if ((int8_t)pl->rest_flag > 0 && --pl->rest_flag == 0) {
            learned = 1;
            level = study(pl, &learned);
            StudyDelay(member) = level * STEPS_PER_LEVEL;
        }
    }
}

/*
 * AskStopResting   [$132b2]
 * The rest.  With show set the rest time is shown, the player first
 * chooses it (RestTimeMenu; leaving it means no rest) and may stop with a
 * key.  Every GameVars->rest_encounter_period steps there is a
 * rest_encounter_chance % chance of an encounter, which stops the rest.
 * Returns 1 when an encounter interrupted the rest.
 */
int8_t AskStopResting(int16_t show)
{
    struct Player *pl;
    uint8_t member;
    uint8_t hour_steps;
    uint8_t redraw_steps;
    int8_t stop;
    int8_t interrupted = 0;

    member = 1;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        StudyDelay(member) = 0;
        member++;
    }
    SetMem(MemberHasTimers, sizeof(MemberHasTimers), 1);
    hour_steps = 0;
    redraw_steps = 0;
    if ((int8_t)show) {
        ClearTextArea(1, 0x11, 0x26, 0x16);
        PrintRestTime(0);
    }
    RestInProgress = 1;
    if ((int8_t)show)
        stop = !RestTimeMenu();
    else
        stop = 0;

    while (!stop && (RestDays > 0 || RestHours > 0 || RestTensOfMinutes > 0 || RestMinutes > 0)) {
        if ((int8_t)show && PollKey()) {
            PrintRestTime(0);
            if (AskYesNo((uint8_t *)MsgStopResting))
                stop = 1;
            else
                ClearStatusLine();
        }
        if (stop)
            continue;
        DecrementRestTime(5, TU_MINUTES);
        redraw_steps++;
        if ((int8_t)show && redraw_steps >= REDRAW_STEPS) {
            PrintRestTime(0);
            redraw_steps = 0;
        }
        AdvanceTime(5, TU_MINUTES);
        RestNaturalHealing((int8_t)show);
        RestStudyTick();
        RestHourlyStudyTick(&hour_steps);
        if (GameVars->rest_encounter_period > 0) {
            RestEncounterCounter++;
            if (RestEncounterCounter >= GameVars->rest_encounter_period) {
                RestEncounterCounter = 0;
                if (RollDice(1, 100) <= (int16_t)GameVars->rest_encounter_chance) {
                    ClearMessageArea();
                    PrintRestTime(0);
                    PrintAt(1, 0x13, 0xf, 0, (int32_t)MsgReposeInterrupted);
                    stop = 1;
                    interrupted = 1;
                    WaitGameSpeed();
                }
            }
        }
    }
    ClearTextArea(1, 0x11, 0x26, 0x16);
    RestInProgress = 0;
    return interrupted;
}

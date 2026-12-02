/* rest_natural_healing.c - module m12cda ($12CDA-$12E80) of the original
 * program.
 *
 * The menu that sets how long the party rests (days, hours, minutes, add,
 * subtract) and the natural healing while resting: every member regains
 * one hit point each 288 rest steps.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_keys.h"

extern __far char MsgWholePartyHealed[]; /* $12E66 */

extern struct Player *PartyList;        /* $757A4 */
extern struct Player *CurrentPlayer;    /* $757A8 */
extern uint8_t MenuSelection;           /* $757B0 */
extern uint8_t SpecialChoiceFlag;       /* $757C6 */
extern char *EmptyTextPtr;              /* $7347A */
extern struct RestTime RestTimeField;   /* $757B2 rest time of the camp menu */
extern uint8_t *RestTimeMenuText;         /* $7350A entries of the rest time menu */
extern uint16_t RestSteps;                 /* $75B14 rest steps since the last natural healing */


#define HEALING_PERIOD  0x120           /* rest steps for one hit point */

/* entries of the rest time menu */
enum { REST_GO, REST_DAYS, REST_HOURS, REST_MINUTES, REST_ADD, REST_SUBTRACT, REST_EXIT };


#define NO_CHOICE    0xff

/*
 * RestTimeMenu   [$12cda]
 * The player picks the unit to change (days, hours or minutes, shown
 * highlighted), adds or subtracts (minutes go by 5), and finally rests
 * (returns 1) or leaves (returns 0).  On the keypad 8 adds, 4 subtracts,
 * 2 and 6 do nothing, any other key leaves.
 */
int8_t RestTimeMenu(void)
{
    uint8_t choice;
    int8_t unit;
    int8_t rest = 0;

    MenuSelection = 1;
    unit = TU_TENS;
    do {
        PrintRestTime(unit);
        MenuInitEntries(6);
        choice = ChooseMenu((int32_t)EmptyTextPtr, RestTimeMenuText, 1, 0);
        if (SpecialChoiceFlag) {
            switch (choice) {
            case KEYPAD(2):
            case KEYPAD(6):
                choice = NO_CHOICE;
                break;
            case KEYPAD(4):
                choice = REST_SUBTRACT;
                break;
            case KEYPAD(8):
                choice = REST_ADD;
                break;
            default:
                choice = REST_EXIT;
                break;
            }
        }
        switch (choice) {
        case REST_GO:
            rest = 1;
            break;
        case REST_DAYS:
            unit = TU_DAYS;
            break;
        case REST_HOURS:
            unit = TU_HOURS;
            break;
        case REST_MINUTES:
            unit = TU_TENS;
            break;
        case REST_ADD:
            if (unit == TU_TENS)
                RestTimeField.unit[TU_MINUTES] += 5;
            else
                RestTimeField.unit[unit]++;
            NormalizeRestTime();
            break;
        case REST_SUBTRACT:
            if (unit == TU_TENS)
                DecrementRestTime(5, TU_MINUTES);
            else
                DecrementRestTime(1, unit);
            NormalizeRestTime();
            break;
        }
    } while (choice != REST_EXIT && choice != REST_GO);
    return rest;
}

/*
 * RestNaturalHealing   [$12dec]
 * One rest step: after HEALING_PERIOD steps every member heals one hit
 * point and a message says so (show_time: redraw the rest time first).
 */
void RestNaturalHealing(int16_t show_time)
{
    int8_t healed;
    struct Player *pl;

    RestSteps++;
    if (RestSteps < HEALING_PERIOD)
        return;
    healed = 0;
    for (pl = PartyList; pl != NULL; pl = pl->next) {
        if (HealPlayer(pl, 1, 0))
            healed = 1;
    }
    if ((int8_t)show_time)
        PrintRestTime(0);
    PrintAt(1, 0x13, 10, 0, (int32_t)MsgWholePartyHealed);
    if (healed)
        ShowPartyList(CurrentPlayer);
    WaitGameSpeed();
    ClearMessageArea();
    RestSteps = 0;
}

/* rest_time.c - module m12792 ($12792-$12CDA) of the original program.
 *
 * The game clock and the rest time of the camp menu.  Both count time in
 * seven units, from the smallest: a fraction of minute, minutes, tens of
 * minutes, hours, days, months, years; TimeUnitSizes gives how many of a
 * unit make one of the next.  Advancing the clock also shortens the
 * effects on the party members (and removes those that run out); a year
 * makes everybody one year older.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_game.h"

extern __far char FmtTwoDigitsPadded[]; /* $12BC2 "0%d" */
extern __far char FmtTwoDigits[];       /* $12BC6 "%d" */
extern __far char MsgRestTime[];        /* $12CCC */
extern __far char TextColon[];          /* $12CD7 ":" */

/* SAS/C built-in: the value of a register (see PrintRestTime) */
extern long __builtin_getreg(int);
#define REG_A5  13

extern uint16_t TimeUnitSizes[7];          /* $71DD2 size of each unit in the one below */
extern uint8_t GameMode;                  /* $75B12 GM_ constants */
extern struct Player *PartyList;        /* $757A4 */
extern struct GameVars *GameVars;       /* $757AC */
extern struct RestTime RestTimeField;   /* $757B2 rest time of the camp menu */
extern uint8_t MemberHasTimers[0x3d];     /* $75B44 per party member (from 1): has effects with a duration */
extern struct StudyState StudyState;   /* $75B81 */





#define EFFECT_STEP  10     /* effects are shortened at most 10 units at a time */

/*
 * SetGameTime   [$12792]
 * Sets the game clock; the year is a word split into two bytes.
 */
void SetGameTime(int16_t fraction, int16_t minutes, int16_t minutes_tens, int16_t hours, int16_t days,
                 int16_t months, int16_t years)
{
    GameVars->clock_fraction = (uint8_t)fraction;
    GameVars->minutes = (uint8_t)minutes;
    GameVars->minutes_tens = (uint8_t)minutes_tens;
    GameVars->hours = (uint8_t)hours;
    GameVars->days = (uint8_t)days;
    GameVars->months = (uint8_t)months;
    GameVars->years = LowByte(years);
    GameVars->years_high = HighByte(years);
}

/*
 * ExpireEffects   [$127fa]
 * Time passes for the effects on the party: count units of the given unit,
 * converted into the smallest unit, are taken from the duration of every
 * effect that has one (10 at a time); an effect whose duration runs out is
 * removed.  A member is checked only while he still has such effects.  In
 * camp nothing happens unless some member is flagged; the original starts
 * that search from the second member (sic).
 */
void ExpireEffects(int16_t count, int16_t unit)
{
    uint16_t left;
    uint8_t step, member, i;
    int8_t u;
    struct Player *pl;
    struct Effect *eff, *next;

    if (GameMode == GM_CAMP) {
        i = 1;
        do {
            i++;
            if (MemberHasTimers[i])
                break;
        } while (i <= GameVars->party_count);
        if (!MemberHasTimers[i])
            return;
    } else {
        SetMem(MemberHasTimers, sizeof(MemberHasTimers), 1);
    }

    left = (uint8_t)count;
    for (u = (int8_t)unit; u > 1; u--)
        left *= TimeUnitSizes[u - 1];

    while (left != 0) {
        step = (left > EFFECT_STEP) ? EFFECT_STEP : (uint8_t)left;
        member = 1;
        for (pl = PartyList; pl != NULL; pl = pl->next, member++) {
            if (!MemberHasTimers[member])
                continue;
            MemberHasTimers[member] = 0;
            eff = pl->effects;
            while (eff != NULL) {
                if (eff->duration == 0) {           /* permanent */
                    eff = eff->next;
                } else if (step < eff->duration) {
                    eff->duration -= step;
                    MemberHasTimers[member] = 1;
                    eff = eff->next;
                } else {
                    next = eff->next;
                    RemoveEffect(pl, eff->type, (struct Player *)eff);
                    eff = next;
                }
            }
        }
        if (left > EFFECT_STEP)
            left -= EFFECT_STEP;
        else
            left = 0;
    }
}

/*
 * CarryTimeUnits   [$12920]
 * Carries each unit of time[] that reached its size into the next one
 * (once per unit).  A full count of years is dropped: the party members
 * become one year older and StudyState.year_passed is set.
 */
void CarryTimeUnits(uint16_t *time)
{
    int8_t u;
    struct Player *pl;

    for (u = 0; u < TU_COUNT; u++) {
        if (time[u] < TimeUnitSizes[u])
            continue;
        if (u == TU_YEARS) {
            for (pl = PartyList; pl != NULL; pl = pl->next)
                pl->age++;
            time[TU_YEARS] -= TimeUnitSizes[TU_YEARS];
            StudyState.year_passed = 1;
        } else {
            time[u + 1]++;
            time[u] -= TimeUnitSizes[u];
        }
    }
}

/*
 * NormalizeRestTime   [$129c0]
 * Carries the units of the rest time; months become days (at most 99).
 */
void NormalizeRestTime(void)
{
    CarryTimeUnits(RestTimeField.unit);
    if (RestTimeField.unit[TU_MONTHS] > 0) {
        RestTimeField.unit[TU_DAYS] += TimeUnitSizes[TU_DAYS] * RestTimeField.unit[TU_MONTHS];
        RestTimeField.unit[TU_MONTHS] = 0;
        if (RestTimeField.unit[TU_DAYS] > 99)
            RestTimeField.unit[TU_DAYS] = 99;
    }
}

/*
 * AdvanceTime   [$129f6]
 * Advances the game clock by count units of the given unit, one at a
 * time with the carries, then lets the effects expire.
 */
void AdvanceTime(int16_t count, int16_t unit)
{
    uint16_t clock[TU_COUNT + 2];   /* + 2: units 7 and 8 (out of range) land here; in
                                     * the original they change the saved frame pointer,
                                     * which lies above the array as these two words do */
    int8_t u;
    uint8_t n;

    clock[TU_FRACTION] = GameVars->clock_fraction;
    clock[TU_MINUTES] = GameVars->minutes;
    clock[TU_TENS] = GameVars->minutes_tens;
    clock[TU_HOURS] = GameVars->hours;
    clock[TU_DAYS] = GameVars->days;
    clock[TU_MONTHS] = GameVars->months;
    clock[TU_YEARS] = GameVars->years;
    for (n = 1; n <= (uint8_t)count; n++) {
        clock[(int8_t)unit]++;
        CarryTimeUnits(clock);
    }
    GameVars->clock_fraction = (uint8_t)clock[TU_FRACTION];
    GameVars->minutes = (uint8_t)clock[TU_MINUTES];
    GameVars->minutes_tens = (uint8_t)clock[TU_TENS];
    GameVars->hours = (uint8_t)clock[TU_HOURS];
    GameVars->days = (uint8_t)clock[TU_DAYS];
    GameVars->months = (uint8_t)clock[TU_MONTHS];
    GameVars->years = (uint8_t)clock[TU_YEARS];
    ExpireEffects((uint8_t)count, (int8_t)unit);
}

/*
 * DecrementRestTime   [$12a96]
 * Takes count units of the given unit from the rest time, borrowing from
 * the larger units; when there is nothing left to borrow (above days) the
 * rest time becomes zero.
 */
void DecrementRestTime(int16_t count, int16_t unit)
{
    uint8_t amount = (uint8_t)count;
    int8_t u = (int8_t)unit;
    int8_t from, i;

    if (RestTimeField.unit[TU_DAYS] == 0 && RestTimeField.unit[TU_HOURS] == 0 && RestTimeField.unit[TU_TENS] == 0 && RestTimeField.unit[TU_MINUTES] == 0)
        return;
    while (amount > RestTimeField.unit[u]) {
        /* the first larger unit that is not zero */
        from = u + 1;
        while (RestTimeField.unit[from] == 0 && from < TU_MONTHS)
            from++;
        if (from == TU_MONTHS) {
            ClearMem((int32_t)&RestTimeField, sizeof(RestTimeField));
            amount = 0;
        } else {
            for (i = from; i >= u + 1; i--) {
                RestTimeField.unit[i]--;
                RestTimeField.unit[i - 1] += TimeUnitSizes[i - 1];
            }
        }
    }
    RestTimeField.unit[u] -= amount;
    NormalizeRestTime();
}

/*
 * TwoDigits   [$12b80]
 * Writes value with at least two digits ("05").
 */
void TwoDigits(int16_t value, uint8_t *text)
{
    if ((uint8_t)value < 10)
        FormatTo((int32_t)text, (int32_t)FmtTwoDigitsPadded, (uint8_t)value);
    else
        FormatTo((int32_t)text, (int32_t)FmtTwoDigits, (uint8_t)value);
}

/*
 * PrintRestTime   [$12bca]
 * Shows the rest time as days:hours:minutes on line 17; the field being
 * edited (unit: TU_DAYS, TU_HOURS or TU_TENS for the minutes) in color 15.
 */
void PrintRestTime(int16_t edited)
{
    /* the locals as in the original frame: an edited unit out of range
     * changes the same bytes above the colors (frame pointer, return
     * address) */
    struct {
        uint8_t pad;
        uint8_t text[41];
        uint16_t color[TU_COUNT];
        uint32_t frame_pointer;
    } f;
    uint16_t minutes;
    int8_t u;
    uint8_t column;

    f.frame_pointer = __builtin_getreg(REG_A5);
    for (u = 0; u < TU_COUNT; u++)
        f.color[u] = 10;
    f.color[(int8_t)edited] = 15;
    PrintAt(1, 0x11, 10, 0, (int32_t)MsgRestTime);
    column = 11;
    for (u = TU_DAYS; u >= TU_HOURS; u--) {
        TwoDigits(RestTimeField.unit[u], f.text);
        PrintAt(column + 1, 0x11, f.color[u], 0, (int32_t)f.text);
        PrintAt(column + 3, 0x11, 10, 0, (int32_t)TextColon);
        column += 3;
    }
    minutes = RestTimeField.unit[TU_TENS] * 10 + RestTimeField.unit[TU_MINUTES];
    TwoDigits(minutes, f.text);
    /* the original leaves the arguments of TwoDigits on the stack under
     * those of PrintAt (which ignores them): passed again here */
    PrintAt(column + 1, 0x11, f.color[TU_TENS], 0, (int32_t)f.text, minutes, f.text);
}

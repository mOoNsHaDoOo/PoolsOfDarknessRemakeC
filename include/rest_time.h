/* rest_time.h - module m12792 ($12792-$12CDA): the game clock and the
 * rest time of the camp menu.  Hand-written interface of src/rest_time.c.
 * Units of time: 0 fraction of minute, 1 minutes, 2 tens of minutes,
 * 3 hours, 4 days, 5 months, 6 years. */
#ifndef POD_REST_TIME_H
#define POD_REST_TIME_H

/* units of time (index of the clock and rest time arrays) */
enum { TU_FRACTION, TU_MINUTES, TU_TENS, TU_HOURS, TU_DAYS, TU_MONTHS, TU_YEARS, TU_COUNT };

/* the rest time of the camp menu (RestTimeField, $757B2; RestMinutes ...
 * RestDays are its words) */
struct RestTime {
    uint16_t unit[TU_COUNT];    /* +$00: count of each unit */
};

/* studying while resting ($75B81) */
struct StudyState {
    uint8_t year_passed;        /* +$00: a year has passed (CarryTimeUnits) */
    uint8_t delay[0x3c];        /* +$01: per party member: rest steps before
                                 * his next spell is learned */
};

void SetGameTime(int16_t fraction, int16_t minutes, int16_t minutes_tens, int16_t hours, int16_t days,
                 int16_t months, int16_t years);
void ExpireEffects(int16_t count, int16_t unit);
void CarryTimeUnits(uint16_t *time);
void NormalizeRestTime(void);
void AdvanceTime(int16_t count, int16_t unit);
void DecrementRestTime(int16_t count, int16_t unit);
void TwoDigits(int16_t value, uint8_t *text);
void PrintRestTime(int16_t edited);

#endif

/* rest_time.h - module m12792 ($12792-$12CDA): the game clock and the
 * rest time of the camp menu.  Hand-written interface of src/rest_time.c.
 * Units of time: 0 fraction of minute, 1 minutes, 2 tens of minutes,
 * 3 hours, 4 days, 5 months, 6 years. */
#ifndef POD_REST_TIME_H
#define POD_REST_TIME_H

/* the time units (TU_*), struct RestTime and struct StudyState are in
 * pod_shared.h */
#include "pod_shared.h"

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

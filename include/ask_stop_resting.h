/* ask_stop_resting.h - module m131a2 ($131A2-$13498): resting in camp
 * (time, healing, studying, encounters).
 * Hand-written interface of src/ask_stop_resting.c. */
#ifndef POD_ASK_STOP_RESTING_H
#define POD_ASK_STOP_RESTING_H

void RestStudyTick(void);
void RestHourlyStudyTick(uint8_t *steps);
int8_t AskStopResting(int16_t show);

#endif

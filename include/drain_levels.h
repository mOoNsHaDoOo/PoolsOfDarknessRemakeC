/* drain_levels.h - module m25c98 ($25C98-$26128): level drain.
 * Hand-written interface of src/drain_levels.c. */
#ifndef POD_DRAIN_LEVELS_H
#define POD_DRAIN_LEVELS_H

void TrimMemorizedSpells(struct Player *pl);
void DrainLevels(struct Player *pl, int16_t levels);

#endif

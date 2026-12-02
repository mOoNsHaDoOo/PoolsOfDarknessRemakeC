/* drain_levels.h - module m25c98 ($25C98-$26128): level drain.
 * Hand-written interface of src/drain_levels.c. */
#ifndef POD_DRAIN_LEVELS_H
#define POD_DRAIN_LEVELS_H

/* experience needed for each level of a class (XpTable, DATA $7132C) */
struct ClassExperience {
    int32_t for_level[12];
};

void TrimMemorizedSpells(struct Player *pl);
void DrainLevels(struct Player *pl, int16_t levels);

#endif

/* spell_meteor_swarm.h - module m43CEA ($43CEA-$4417A): Meteor Swarm and
 * Power Word, Kill.
 * Hand-written interface of src/spell_meteor_swarm.c. */
#ifndef POD_SPELL_METEOR_SWARM_H
#define POD_SPELL_METEOR_SWARM_H

/* a square of the combat map; y first, so that the two bytes form a word
 * like the locals of the original (see MeteorLineOfSight) */
struct MapPos {
    int8_t y, x;
};

int8_t MeteorLineOfSight(int16_t attempt, int16_t meteor, int8_t *from_y, int8_t *from_x,
                       int8_t *target_y, int8_t *end_y, int8_t *target_x, int8_t *end_x,
                       uint16_t *distance);
void SpellMeteorSwarm(void);
void SpellPowerWordKill(void);

#endif

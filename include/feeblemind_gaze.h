/* feeblemind_gaze.h - module m25514 ($25514-$25684): invisibility to
 * animals, confusing gaze.  Hand-written interface of src/feeblemind_gaze.c. */
#ifndef POD_FEEBLEMIND_GAZE_H
#define POD_FEEBLEMIND_GAZE_H

void EffectInvisibleToAnimals(struct Player *pl, struct Effect *ef, int16_t removing);
void FeeblemindGaze(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

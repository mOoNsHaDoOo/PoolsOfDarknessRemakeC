/* cloud_coughing.h - module m2471a ($2471A-$247B8): weakness, coughing.
 * Hand-written interface of src/cloud_coughing.c. */
#ifndef POD_CLOUD_COUGHING_H
#define POD_CLOUD_COUGHING_H

void WeakenedEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void CloudCoughing(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

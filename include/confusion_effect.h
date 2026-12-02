/* confusion_effect.h - module m24876 ($24876-$24B36): blindness, disease,
 * confusion.  Hand-written interface of src/confusion_effect.c. */
#ifndef POD_CONFUSION_EFFECT_H
#define POD_CONFUSION_EFFECT_H

void BlindnessEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void DiseaseEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void ConfusionEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

/* mirror_image_effect.h - module m245f0 ($245F0-$2471A): invisibility,
 * mirror images.  Hand-written interface of src/mirror_image_effect.c. */
#ifndef POD_MIRROR_IMAGE_EFFECT_H
#define POD_MIRROR_IMAGE_EFFECT_H

void InvisibleEffect(struct Player *pl, struct Effect *ef, int16_t removing);
void EffectToHitPlus1FlagBit7(struct Player *pl, struct Effect *ef, int16_t removing);
void MirrorImageEffect(struct Player *pl, struct Effect *ef, int16_t removing);

#endif

/* translate_colours.h - module m50a0e ($50A0E-$50B16): colour
 * translation of an image.
 * Hand-written interface of src/translate_colours.c. */
#ifndef POD_TRANSLATE_COLOURS_H
#define POD_TRANSLATE_COLOURS_H

void CopyColourMap(uint8_t *map, uint8_t *copy);
void TranslateImageColours(uint8_t *glib, int16_t entry, uint8_t *map);

#endif

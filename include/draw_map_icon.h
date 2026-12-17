/* draw_map_icon.h - module m47150 ($47150-$47AD2): icons of the overhead map.
 * Hand-written interface of src/draw_map_icon.c. */
#ifndef POD_DRAW_MAP_ICON_H
#define POD_DRAW_MAP_ICON_H

void DrawMapIcon(int16_t column, int16_t row, int16_t icon, int16_t to_hidden, int16_t frame);
void FreeMapIconSets(void);

#endif

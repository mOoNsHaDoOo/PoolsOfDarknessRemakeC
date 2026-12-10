/* print_text_box.h - module m2cde2 ($2CDE2-$2D128): text in a box, bars of
 * spaces.  Hand-written interface of src/print_text_box.c. */
#ifndef POD_PRINT_TEXT_BOX_H
#define POD_PRINT_TEXT_BOX_H

#define BOX_RIGHT        0x26   /* right text column inside the screen frame: boxes,
                                   lists, the combat panel */

void PrintTextBox(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour, int16_t background,
                  int16_t clear, char *text);
void PrintSpacesAt(int16_t column, int16_t row, int16_t colour, int16_t count);

#endif

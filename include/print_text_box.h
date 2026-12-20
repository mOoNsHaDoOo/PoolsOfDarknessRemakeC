/* print_text_box.h - module m2cde2 ($2CDE2-$2D128): text in a box, bars of
 * spaces.  Hand-written interface of src/print_text_box.c. */
#ifndef POD_PRINT_TEXT_BOX_H
#define POD_PRINT_TEXT_BOX_H

#define BOX_RIGHT        0x26   /* right text column inside the screen frame: boxes,
                                   lists, the combat panel */

/* the text box under the picture: columns TEXT_BOX_LEFT..BOX_RIGHT, rows
 * TEXT_BOX_TOP..TEXT_BOX_BOTTOM (scripts, shops, treasure, ...); its last
 * two rows, from TEXT_BOX_LOW_TOP, hold the short messages and questions
 * of the item screen, the shops and the character screen */
#define TEXT_BOX_LEFT    1
#define TEXT_BOX_TOP     0x11
#define TEXT_BOX_LOW_TOP 0x15
#define TEXT_BOX_BOTTOM  0x16

void PrintTextBox(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour,
                  int16_t background, int16_t clear, char *text);
void PrintSpacesAt(int16_t column, int16_t row, int16_t colour, int16_t count);

#endif

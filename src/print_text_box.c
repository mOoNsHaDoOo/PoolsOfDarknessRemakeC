/* print_text_box.c - module m2cde2 ($2CDE2-$2D128) of the original program.
 *
 * Text printed in a box of text cells, word by word: a word that does not
 * fit goes to the next line, and when the box is full the player is asked
 * to press a button before the box is cleared for the rest.  The cursor
 * (TextColumn, TextRow) is kept between calls, so that texts follow each
 * other in the same box.
 *
 * Hand-written from the original machine code; checked by tools/difftest.py.
 */
#include "pod.h"
#include "pod_vars.h"

extern uint8_t TextColumn;                 /* $7759F text cursor */
extern uint8_t TextRow;                    /* $76AD4 */
extern int8_t CombatJustEnded;                   /* $75E24 print the text slowly */

extern __far char FmtSpaces[];           /* $2D122 "%( %)": count spaces */

#define MESSAGE_ROW      0x17
#define BACKGROUND_LOW   6
#define SCREEN_COLUMNS   0x28
#define SCREEN_ROWS      0x19

/* prints one character at the cursor and moves the cursor right */
static void put_char(uint8_t colour, uint8_t background, char ch)
{
    PrintCharAt(TextColumn, TextRow, colour, background, 1, ch);
    if (CombatJustEnded)
        WaitMillis(GameVars->game_speed * 3);
    TextColumn++;
}

/*
 * PrintTextBox   [$2cde2]
 * Prints text in the box (left, top)-(right, bottom), going on from the
 * cursor when it is inside the box (from the top left corner after
 * clearing the box with clear).  The background is by default that of
 * the rows (lower window from row 23).
 */
void PrintTextBox(int16_t left, int16_t top, int16_t right, int16_t bottom, int16_t colour, int16_t background,
                  int16_t clear, uint8_t *text)
{
    uint8_t x0 = (uint8_t)left, y0 = (uint8_t)top, x1 = (uint8_t)right, y1 = (uint8_t)bottom;
    uint8_t fg = (uint8_t)colour;
    uint8_t bg = (uint8_t)background;
    char *s = (char *)text;
    int16_t start, end, last;

    UpdateScreen();
    if (bg == 0)
        bg = (y0 >= MESSAGE_ROW) ? BACKGROUND_LOW : 0;
    /* sic: the bottom row is checked against the number of columns */
    if (x0 >= SCREEN_COLUMNS || y0 >= SCREEN_ROWS || x1 >= SCREEN_COLUMNS || y1 >= SCREEN_COLUMNS)
        return;
    if (TextColumn < x0 || TextColumn > x1 || TextRow < y0 || TextRow > y1) {
        TextColumn = x0;
        TextRow = y0;
    }
    if ((int8_t)clear) {
        ClearTextArea(x0, y0, x1, y1);
        TextColumn = x0;
        TextRow = y0;
    }

    start = 0;
    last = StrLength((int32_t)s) - 1;
    if (last < 0)
        return;
    do {
        /* the next word: leading punctuation, letters up to a space or a
         * punctuation mark, the punctuation after it */
        end = start;
        while (end < last && IsPunctuation(s[end]))
            end++;
        while (end < last && !IsPunctuation(s[end]) && s[end] != ' ')
            end++;
        if (s[end] != ' ') {
            while (end + 1 < last && IsPunctuation(s[end + 1]))
                end++;
        }

        if (TextColumn + (end - start) > x1) {
            /* a word that fits but for its space is printed first */
            if (TextColumn + (end - start) == x1 + 1 && s[end] == ' ') {
                end--;
                for (; start <= end; start++)
                    put_char(fg, bg, s[start]);
            }
            TextColumn = x0;
            TextRow++;
            while (start <= last && s[start] == ' ')
                start++;
            if (TextRow > y1 && start < last) {
                /* the box is full: wait, clear it, go on at the top
                 * (only up to the end of the word measured: the rest of
                 * it is printed when it is measured again) */
                TextColumn = x0;
                TextRow = y0;
                ClearStatusLine();
                PressButtonToContinue();
                ClearTextArea(x0, y0, x1, y1);
                for (; start <= end; start++)
                    put_char(fg, bg, s[start]);
            }
        } else {
            for (; start <= end; start++)
                put_char(fg, bg, s[start]);
        }
    } while (start <= last);
    if (TextColumn > x1) {
        TextColumn = x0;
        TextRow++;
    }
}

/*
 * PrintSpacesAt   [$2d0e4]
 * count spaces in the colour (as background too): a bar.
 */
void PrintSpacesAt(int16_t column, int16_t row, int16_t colour, int16_t count)
{
    PrintAt((uint8_t)column, (uint8_t)row, (uint8_t)colour, (uint8_t)colour, (int32_t)FmtSpaces,
            (uint16_t)(uint8_t)count);
}
